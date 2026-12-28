"""Synthetic mcpp records and placeholder libraries; no toolchain or real release."""

import hashlib
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_offscreen_fixture_test import PACKER, PORTABLE, ROOT, WINDOWS
import sdk_consumer_stage as local


class OffscreenArtifacts(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(local, "compiler_info", return_value={}))
        self.enterContext(patch.object(PACKER, "link_edge", return_value=["-lm", "User32.lib"]))
        self.enterContext(patch.object(PACKER, "msvc_runtime", return_value="MD"))

    def build(self, platform, *, full=False):
        self.work = Path(self.enterContext(TemporaryDirectory(prefix="offscreen SDK "))).resolve()
        output = self.work / "target/build"
        self.result = output / "result.json"
        win = platform == "windows"
        runtime = "toolchain-coupled" if win else "host-coupled"
        members = [(ROOT / name).as_posix() for name in ("packages/ui", "examples/workbench")]
        (self.work / "mcpp.toml").write_text(
            f'[workspace]\nmembers={json.dumps(members)}\n[workspace.build]\ncxx_runtime="{runtime}"\n')
        records = []
        base = PACKER.link_order(ROOT, platform)
        args = SimpleNamespace(repo_root=ROOT, platform=platform, with_offscreen=True)
        args.with_tools = args.with_widgets = args.with_content = full
        for item in base + PACKER.optional_libraries(args, base):
            name = item["name"]
            path = output / "bin" / item["package"] / (name + ".lib" if win else f"lib{name}.a")
            path.parent.mkdir(parents=True)
            path.write_bytes(name.encode())
            records.append(dict(kind="static", name=name, path=str(path)))
        for name in ("example_workbench", "hello_window") if full else ("example_workbench",):
            program = output / "bin" / name.replace("_", "-") / (name + ".exe" if win else name)
            program.parent.mkdir()
            program.write_bytes(b"fixture")
            records.append(dict(kind="bin", name=name, path=str(program)))
        config = dict(profile="release", outputDir=str(output), triple=f"x86_64-pc-{platform}-fixture")
        self.data = dict(status="ok", command="fixture", configuration=config, artifacts=records, finishedAt=1)
        pointer = dict(status="ok", finishedAt=1, result=str(self.result))
        (output.parent / ".last-result.json").write_text(json.dumps(dict(data=pointer)))
        self.save()

    def save(self):
        self.result.write_text(json.dumps(dict(data=self.data, mcpp="fixture")))

    def test_current_build_and_manifest(self):
        for key in ("git", "mcpp_info", "compiler_info", "vendored_dependencies", "linux_package_versions"):
            self.enterContext(patch.object(PACKER, key, return_value="fixture" if key == "git" else {}))
        for platform, expected in (("windows", WINDOWS), ("linux", PORTABLE)):
            self.build(platform)
            args, base, origin = local.inputs(self.work, platform, with_offscreen=True)
            self.assertFalse(args.with_tools or args.with_widgets or args.with_content)
            self.assertEqual(origin["result_sha256"], hashlib.sha256(self.result.read_bytes()).hexdigest())
            args.package_root, args.mode, args.mcpp = self.work / "prefix", "release", "fixture"
            (args.package_root / "include").mkdir(parents=True)
            (args.package_root / "include/check.hpp").write_text("#pragma once\n")
            with patch.object(PACKER, "check_clean") as clean:
                PACKER.finalize(args)
            self.assertEqual(clean.call_args_list, [call(ROOT, allow_untracked=False)] * 2)
            report = json.loads((args.package_root / "manifest.json").read_bytes())
            self.assertEqual(report["link_names"], [lib["name"] for lib in base])
            self.assertEqual(set(report["components"]), set(expected))
            self.assertTrue(report["package"].endswith("-release-offscreen"))
            sample = args.package_root / report["consumer_sample"] / "offscreen"
            self.assertEqual({item.name for item in sample.iterdir()}, {"CMakeLists.txt", "main.cpp"})
            hashes = {item["path"]: item["sha256"] for item in report["files"]}
            for part, requires in expected.items():
                component = report["components"][part]
                self.assertEqual(component["requires"], requires)
                self.assertNotIn(component["library"], report["libraries"])
                self.assertEqual(hashes[component["library"]], hashlib.sha256(("cgpui_" + part).encode()).hexdigest())

    def test_reject_missing_duplicate_foreign_or_wrong_kind_even_if_file_exists(self):
        self.build("windows")
        records = self.data["artifacts"]
        for name in ("cgpui_renderer", "cgpui_native_pass", "cgpui_external_dx12", "example_workbench"):
            row = next(item for item in records if item["name"] == name)
            self.assertTrue(Path(row["path"]).is_file())
            for bad in ([], [row, row], [dict(row, path=str(self.work / "other"))],
                        [dict(row, kind="other")], [dict(row, name="wrong")]):
                self.data["artifacts"] = [item for item in records if item != row] + bad
                self.save()
                with self.subTest(name=name, bad=bad), self.assertRaisesRegex(ValueError, name):
                    local.inputs(self.work, "windows", with_offscreen=True)

    def test_recheck_before_copying(self):
        self.build("linux")
        args, base, _ = local.inputs(self.work, "linux", with_offscreen=True)
        destination = self.work / "copy"
        self.data["command"] = "different build"
        self.save()
        with self.assertRaisesRegex(SystemExit, "build changed"):
            PACKER.copy_libraries(args, base + PACKER.optional_libraries(args, base), destination)
        self.assertFalse(destination.exists())

    def test_full_install_requires_both_demos_and_all_archives_from_one_result(self):
        for platform in ("windows", "linux"):
            self.build(platform, full=True)
            args, _, _ = local.inputs(self.work, platform, full=True)
            self.assertTrue(args.with_tools and args.with_widgets and args.with_content and args.with_offscreen)
            self.assertEqual(args.executable, ["hello-window/hello_window", "example-workbench/example_workbench"])
            rows = self.data["artifacts"]
            for name in ("hello_window", "example_workbench", "cgpui_devtools", "cgpui_charts", "cgpui_data_grid"):
                row = next(item for item in rows if item["name"] == name)
                for bad in ([], [row, row], [dict(row, kind="other")]):
                    self.data["artifacts"] = [item for item in rows if item != row] + bad
                    self.save()
                    with self.subTest(name=name, bad=bad), self.assertRaisesRegex(ValueError, name):
                        local.inputs(self.work, platform, full=True)


if __name__ == "__main__":
    unittest.main()
