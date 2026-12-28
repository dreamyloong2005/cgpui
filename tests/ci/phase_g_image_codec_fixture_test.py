"""Test Phase G archive selection without running a build or a package script."""

import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

CI = Path(__file__).resolve().parents[2] / "scripts/ci"
sys.path.insert(0, str(CI))
from phase_g_image_codec import codec_layout

EDGE = 'cgpui.image-codec = { path = "../image-codec" }\n'
SPEC = """[package]
namespace = "cgpui"
name = "image-codec"
[targets.cgpui_image_codec]
kind = "lib"
"""


class PhaseGImageCodec(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix="Phase G ")))
        self.renderer = self.root / "packages/renderer/mcpp.toml"
        self.codec = self.root / "packages/image-codec/mcpp.toml"
        self.renderer.parent.mkdir(parents=True)
        self.codec.parent.mkdir()
        self.renderer.write_text("[dependencies]\n")
        self.codec.write_text(SPEC)

    def test_only_active_direct_edges_enable_the_archive(self):
        self.renderer.write_text('[build-dependencies]\n' + EDGE +
                                 """[target.'cfg(os = "linux")'.dependencies]\n""" + EDGE)
        self.assertEqual(codec_layout(self.root, "windows"), "embedded")
        self.assertEqual(codec_layout(self.root, "linux"), "split")
        self.renderer.write_text("[dependencies]\n" + EDGE)
        for platform in ("linux", "windows"):
            self.assertEqual(codec_layout(self.root, platform), "split")

    def test_unexpected_edges_and_archive_targets_fail_closed(self):
        for bad in (EDGE.replace("../image-codec", "../other"), 'cgpui.image-codec = "0.1"'):
            self.renderer.write_text("[dependencies]\n" + bad)
            with self.assertRaisesRegex(SystemExit, "dependency"):
                codec_layout(self.root, "windows")
        self.renderer.write_text("[dependencies]\n" + EDGE)
        for bad in (SPEC.replace("image-codec", "other"), SPEC.replace("lib", "bin"),
                    SPEC.replace("cgpui_image_codec", "other"), SPEC.replace('"cgpui"', '"vendor"')):
            self.codec.write_text(bad)
            with self.assertRaisesRegex(SystemExit, "target"):
                codec_layout(self.root, "linux")

    def test_both_wrappers_extend_the_checked_library_list_once(self):
        for wrapper, archive, loop, manifest in (
                ("windows-package.ps1", "cgpui_image_codec.lib", "foreach ($library in",
                 "libraries = @($libraries.Keys"),
                ("linux-package.sh", "libcgpui_image_codec.a", "for entry in",
                 '"$mode" "${libraries[@]}"')):
            source = (CI / wrapper).read_text("utf-8")
            self.assertEqual(source.count(archive), 1)
            self.assertLess(source.index("phase_g_image_codec.py"), source.index(archive))
            self.assertLess(source.index(archive), source.index(loop))
            self.assertLess(source.index(loop), source.index(manifest))
            self.assertLessEqual(len(source.splitlines()), 190)

    @unittest.skipUnless(sys.platform in ("linux", "win32"), "native Phase G shell")
    def test_native_staging_ignores_stale_archive_and_requires_active_one(self):
        # Extract only the list and its existing copy loop. No output cleanup,
        # workspace generation, dependency setup or mcpp invocation.
        folder = self.root / "scripts/ci"
        folder.mkdir(parents=True)
        shutil.copyfile(CI / "phase_g_image_codec.py", folder / "phase_g_image_codec.py")
        binary = self.root / "bin"
        if sys.platform == "win32":
            source = (CI / "windows-package.ps1").read_text("utf-8")
            body = source[source.index("$libraries = [ordered]"):source.index("$demo =")]
            entries = [(part, lib) for lib, part in re.findall(r'"(\w+\.lib)" = "([\w-]+)"', body)]
            archive = "cgpui_image_codec.lib"
            script = folder / "stage.ps1"
            script.write_text("""$ErrorActionPreference = "Stop"
trap { [Console]::Error.WriteLine($_.Exception.Message); exit 1 }
$repoRoot = $PWD.Path
$binaryRoot = Join-Path $repoRoot "bin"
$libRoot = $args[0]
$Mode = "Release"
""" + body + "Write-Output $libraries.Keys\n")
            command = [shutil.which("pwsh") or "powershell.exe", "-NoProfile", "-NonInteractive", "-File", script]
        else:
            source = (CI / "linux-package.sh").read_text("utf-8")
            body = source[source.index("libraries=("):source.index('demo="')]
            entries = re.findall(r'^  "([\w-]+)/(\w+\.a)"', body, re.M)
            archive = "libcgpui_image_codec.a"
            script = folder / "stage.sh"
            script.write_text("""set -euo pipefail
repo_root="$PWD"
binary_root="$PWD/bin"
lib_root="$1"
mode=release
""" + body + """printf '%s\\n' "${libraries[@]}"\n""")
            command = ["bash", script]

        def stage(name):
            output = self.root / name
            output.mkdir()
            result = subprocess.run([*command, output], cwd=self.root, capture_output=True,
                                    text=True, timeout=30, errors="replace",
                                    env={**os.environ, "PYTHONPATH": str(CI), "PYTHONDONTWRITEBYTECODE": "1"})
            return result, sorted(path.name for path in output.iterdir())

        self.assertIn(("renderer", "cgpui_renderer.lib" if sys.platform == "win32" else "libcgpui_renderer.a"), entries)
        for part, lib in entries:
            (binary / part).mkdir(parents=True, exist_ok=True)
            (binary / part / lib).touch()
        expected = [lib for _, lib in entries]
        self.renderer.write_text("[dependencies]\n" + EDGE)
        missing, _ = stage("missing")
        self.assertNotEqual(missing.returncode, 0)
        self.assertIn(archive, missing.stderr)

        (binary / "image-codec").mkdir()
        (binary / "image-codec" / archive).touch()
        for name, edge, libs in (("split", EDGE, expected + [archive]), ("legacy", "", expected)):
            self.renderer.write_text("[dependencies]\n" + edge)
            result, copied = stage(name)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(copied, sorted(libs))
            self.assertEqual(result.stdout.splitlines(), libs)


if __name__ == "__main__":
    unittest.main()
