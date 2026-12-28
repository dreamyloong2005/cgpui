"""Exercise the Windows SDK wrapper's real paths, archiver and sidecar, without invoking Git or mcpp."""

from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

CI = Path(__file__).resolve().parents[2] / "scripts/ci"


@unittest.skipUnless(sys.platform == "win32", "Windows SDK wrapper")
class ZipWrapper(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix="SDK ZIP ")))
        folder = self.root / "scripts/ci"
        folder.mkdir(parents=True)
        for name in ("create-release-artifact.py", "release_zip.py"):
            shutil.copyfile(CI / name, folder / name)
        source = (CI / "windows-sdk-package.ps1").read_text("utf-8")
        setup, start, rest = source.partition("# Tracked changes would not reach")
        _, end, tail = rest.partition('$env:SOURCE_DATE_EPOCH =')
        self.assertTrue(start and end)
        # The staged package already exists. Remove the entire worktree/build
        # section, not any of the actual argument parsing or ZIP generation.
        script = folder / "archive.ps1"
        script.write_text(setup + end + tail, encoding="utf-8")
        self.cmd = [shutil.which("pwsh") or "powershell.exe", "-NoProfile", "-NonInteractive",
                    "-File", script, "-Mode", "Release", "-WithOffscreen"]

    def invoke(self, *args):
        return subprocess.run([*self.cmd, *args], cwd=self.root, capture_output=True,
                              text=True, errors="replace", timeout=30)

    def test_separate_output_roots_same_install_and_valid_sha256_sidecars(self):
        root = self.root / "build/release/ide-workbench"
        name = "cgpui-sdk-windows-x64-release-offscreen"
        baseline = None
        for subdir, args, method in (("", [], ZIP_STORED),
                                     ("deflate-9", ["-ZipMethod", "DEFLATE-9"], ZIP_DEFLATED)):
            stage = root / subdir / "windows-release-offscreen"
            stage.mkdir(parents=True)
            (stage / "manifest.json").write_text(json.dumps(
                dict(platform="windows", mode="release", architecture="x64")))
            (stage / "sample.lib").write_bytes(b"example" * 5000)
            result = self.invoke(*args)
            self.assertEqual(result.returncode, 0, result.stderr)
            target = stage.parent / (name + ".zip")
            digest = sha256(target.read_bytes()).hexdigest()
            self.assertEqual(target.with_suffix(".zip.sha256").read_bytes(),
                             f"{digest}  {target.name}\n".encode())
            with ZipFile(target) as package:
                files = {entry.filename: package.read(entry) for entry in package.infolist()}
                self.assertEqual({entry.compress_type for entry in package.infolist()}, {method})
                self.assertEqual(len(files), 3)
                if not baseline:
                    baseline = files
                self.assertEqual(files, baseline)
        with ZipFile(root / (name + ".zip")) as original:
            self.assertTrue(all(entry.compress_type == ZIP_STORED for entry in original.infolist()))

    def test_reject_unknown_method_and_outside_build_before_writes(self):
        for args in [("-ZipMethod", "deflate-1"), ("-ZipMethod", "deflate-9", "-OutputRoot", "outside")]:
            self.assertNotEqual(self.invoke(*args).returncode, 0)
        self.assertFalse((self.root / "outside").exists())
        self.assertFalse((self.root / "build").exists())


if __name__ == "__main__":
    unittest.main()
