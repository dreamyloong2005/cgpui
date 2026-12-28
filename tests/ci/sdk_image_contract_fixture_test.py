"""Reject ambiguous archive lists and loaded objects without invoking a compiler."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from phase_g_image_codec import codec_layout
from sdk_consumer_links import audit_orders
from sdk_consumer_links_fixture_test import LinkReplyFixture
from sdk_image_consumer import stage_sample, verify
from sdk_image_contract import CASES, check_members, check_package, library


class ImagePackage(LinkReplyFixture):
    @unittest.skipUnless(sys.platform == "win32" and shutil.which("pwsh"), "Windows PowerShell")
    def test_compiler_on_path_is_not_a_developer_shell(self):
        script = Path(__file__).resolve().parents[2] / "scripts/ci/windows-image-consumer.ps1"
        # Stop at the shell setup boundary. No VS invocation or package access.
        prefix, marker, _ = script.read_text("utf-8").partition("  $vswhere =")
        self.assertTrue(marker)
        (self.build / "cl.exe").touch()
        stub = self.build / "shell.ps1"
        stub.write_text(prefix + "  exit 0\n}\nexit 1\n")
        env = dict(os.environ, PATH=str(self.build), VSCMD_ARG_TGT_ARCH="", LIB="", INCLUDE="")
        subprocess.run([shutil.which("pwsh"), "-NoProfile", "-File", stub, "unused"],
                       env=env, check=True, timeout=30)

    def package(self, platform, split, phase_g=False):
        names = ["cgpui_renderer", "cgpui_core"]
        if split:
            names.insert(1, "cgpui_image_codec")
        paths = [library(name, platform) for name in names]
        for path in paths:
            (self.sdk / path).write_bytes(b"archive")
        row = dict(platform=platform, mode="release", schema_version=1 if phase_g else 4, libraries=paths)
        if not phase_g:
            row.update(link_names=names, cmake_config="lib/cmake/cgpui/cgpuiConfig.cmake", msvc_runtime="MD")
        return row

    def test_native_lists_and_stale_leaf(self):
        for platform in ("windows", "linux", "macos"):
            for phase_g in (False, True):
                if phase_g and platform == "macos":
                    continue

                def inspect(row, layout):
                    return check_package(self.sdk, row, platform, layout, phase_g=phase_g)

                stock = self.package(platform, False, phase_g)
                self.assertEqual(inspect(stock, "embedded")[1], stock["libraries"][:1 if phase_g else 2])
                split = self.package(platform, True, phase_g)
                self.assertEqual(inspect(split, "split")[1], split["libraries"][:2 if phase_g else 3])
                with self.assertRaisesRegex(ValueError, "Undeclared"):
                    inspect(stock, "embedded")
                with self.assertRaises(ValueError):
                    inspect(split, "embedded")
                (self.sdk / split["libraries"][1]).unlink()
                with self.assertRaises(ValueError):
                    inspect(split, "split")

    def test_wrong_order_runtime_and_unrelated_inputs(self):
        for platform in ("windows", "linux", "macos"):
            row = self.package(platform, True)
            paths = row["libraries"]
            for change in (dict(libraries=paths[::-1], link_names=row["link_names"][::-1]),
                           dict(libraries=paths * 2), dict(link_names=row["link_names"][:-1]),
                           dict(mode="debug"), dict(schema_version=1), dict(cmake_config="elsewhere")):
                with self.assertRaises(ValueError):
                    check_package(self.sdk, row | change, platform, "split")
            if platform == "windows":
                with self.assertRaises(ValueError):
                    check_package(self.sdk, row | dict(msvc_runtime="MT"), platform, "split")
            for name in ("cgpui_media_mjpeg", "../lib/cgpui_other"):
                path = library(name, platform)
                if "../" not in path:
                    (self.sdk / path).write_bytes(b"archive")
                extra = dict(libraries=paths + [path], link_names=row["link_names"] + [name])
                with self.assertRaises(ValueError):
                    check_package(self.sdk, row | extra, platform, "split")

    def test_configured_links_must_match_even_if_symbols_would_resolve(self):
        targets = self.stage(False, False, False)
        expected = {name: [links] for name, links in targets.items()}
        args = self.build, self.sdk, self.base, expected
        entry = "sdk_consumer.json"
        row = json.loads((self.reply / entry).read_bytes())
        row["link"]["commandFragments"].append(dict(role="libraries", fragment="-framework CoreGraphics"))
        self.write(entry, row)
        self.assertEqual(audit_orders(*args, frameworks=["CoreGraphics"]), targets)
        with self.assertRaises(ValueError):
            audit_orders(*args)
        self.link("sdk_consumer", self.base[::-1])
        with self.assertRaises(ValueError):
            audit_orders(*args, frameworks=["CoreGraphics"])

    def test_incomplete_base_cannot_be_signed_off_as_a_full_sdk(self):
        platform = {"win32": "windows", "linux": "linux", "darwin": "macos"}[sys.platform]
        split = codec_layout(Path(__file__).resolve().parents[2], platform) == "split"
        row = self.package(platform, split)
        (self.sdk / "manifest.json").write_text(json.dumps(row))
        with self.assertRaisesRegex(ValueError, "workbench dependency graph"):
            verify(self.build, self.sdk)
        self.assertFalse((self.build / "images").exists())

    def test_external_sources_have_no_checkout_includes(self):
        sample = self.build / "source"
        stage_sample(sample)
        self.assertEqual({p.name for p in sample.iterdir()},
                         {"CMakeLists.txt", "image_samples.hpp", *(case + "_decode_test.cpp" for case in CASES)})
        for path in sample.iterdir():
            self.assertNotIn("../", path.read_text("utf-8"))


class ImageMaps(unittest.TestCase):
    def test_member_ownership_and_dead_stripping(self):
        link = Path(self.enterContext(TemporaryDirectory())) / "images.map"
        for platform, row in (("windows", " 0001:00000000 symbol f {}:{}.obj\n"),
                              ("linux", "/Local SDK/lib/lib{}.a({}.o)\n"),
                              ("macos", "[  5] /Local SDK/lib/lib{}.a[17]({}.o)\n")):
            for layout in ("embedded", "split"):
                owner = "cgpui_image_codec" if layout == "split" else "cgpui_renderer"
                decoder = row.format(owner, "image_decode_stb")
                detect = row.format(owner, "image_format_detection")
                gif = row.format("cgpui_renderer", "gif_decode_stb") + row.format("cgpui_renderer", "gif_metadata")
                for case in CASES:
                    valid = decoder + (detect if case != "gif_only" else "") + (gif if case != "image" else "")
                    link.write_text(valid)
                    self.assertEqual(len(check_members(link, platform, layout, case)), len(valid.splitlines()))
                    for bad in (valid[len(decoder):], valid + row.format("cgpui_ui", "runtime"),
                                valid.replace(owner + (":" if platform == "windows" else ".a"), "wrong:"),
                                decoder + (gif if case == "image" else detect)):
                        link.write_text(bad)
                        with self.assertRaises(ValueError):
                            check_members(link, platform, layout, case)


if __name__ == "__main__":
    unittest.main()
