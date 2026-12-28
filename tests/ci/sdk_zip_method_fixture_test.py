"""The Windows SDK ZIP method changes download bytes, not the release inventory."""

from hashlib import sha256
from importlib import import_module
from io import BytesIO
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo
import zlib

CI = Path(__file__).resolve().parents[2] / "scripts/ci"
sys.path.insert(0, str(CI))
ARCHIVE = import_module("create-release-artifact")
NAME = "cgpui-sdk-windows-x64-release"
EPOCH = 1704067200 + 45296
STAMP = (2024, 1, 1, 12, 34, 56)


def reference(files, method):
    """Independent pre-option writer; explicitly set level 9 only for the trial."""
    buffer = BytesIO()
    with ZipFile(buffer, "w", compression=ZIP_STORED) as package:
        for name, data in sorted(files.items()):
            entry = ZipInfo(f"{NAME}/{name}", STAMP)
            entry.create_system = 3
            entry.external_attr = (0o755 if name.startswith("bin/") else 0o644) << 16
            if method == ZIP_STORED:
                entry.compress_type = ZIP_STORED
                package.writestr(entry, data)
            else:
                package.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    return buffer.getvalue()


class ZipMethod(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix="SDK ZIP ")))
        self.stage = self.root / "input"
        # The long match history distinguishes level nine from the zlib default.
        symbols = b"".join(f"symbol-{i % 1221:04}-namespace-{i % 71:03}\n".encode() for i in range(3000))
        self.files = {"lib/cgpui_ui.lib": symbols, "include/cgpui/图.hpp": b"#pragma once\n",
                      "bin/sample.exe": b"sample", "metadata/empty.txt": b""}
        for name, data in self.files.items():
            path = self.stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    def test_stored_default_matches_legacy_bytes(self):
        expected = reference(self.files, ZIP_STORED)
        for key, kwargs in (("default", {}), ("explicit", {"method": "stored"})):
            target = self.root / f"{key}.zip"
            ARCHIVE.write_zip(target, self.stage, NAME, EPOCH, **kwargs)
            self.assertEqual(target.read_bytes(), expected)

    def test_deflate_nine_reproduces_bytes_and_preserves_members(self):
        expected = reference(self.files, ZIP_DEFLATED)
        for key in ("first", "second"):
            target = self.root / f"{key}.zip"
            ARCHIVE.write_zip(target, self.stage, NAME, EPOCH, method="deflate-9")
            self.assertEqual(target.read_bytes(), expected)
        original = reference(self.files, ZIP_STORED)
        self.assertLess(len(expected), len(original))
        with ZipFile(BytesIO(original)) as before, ZipFile(target) as after:
            self.assertEqual(before.namelist(), after.namelist())
            for old, new in zip(before.infolist(), after.infolist(), strict=True):
                self.assertEqual(new.compress_type, ZIP_DEFLATED)
                self.assertEqual(new.date_time, STAMP)
                for field in ("create_system", "external_attr", "flag_bits", "CRC", "file_size", "extra", "comment"):
                    self.assertEqual(getattr(old, field), getattr(new, field))
                self.assertEqual(after.read(new), self.files[new.filename.removeprefix(NAME + "/")])

    def invoke(self, output, platform, *options):
        manifest = dict(platform=platform, mode="release", architecture="x64")
        if platform == "macos":
            manifest.update(architecture="arm64", deployment_target="26.0")
        (self.stage / "manifest.json").write_bytes(json.dumps(manifest).encode())
        return subprocess.run(
            [sys.executable, "-B", CI / "create-release-artifact.py", "--platform", platform,
             "--package-root", self.stage, "--package-name", NAME, "--archive-name", output.name,
             "--output", output, *options], env=dict(os.environ, SOURCE_DATE_EPOCH=str(EPOCH)),
            capture_output=True, text=True, timeout=20)

    def test_cli_keeps_release_manifest_and_hashes_archive(self):
        baseline = None
        for key, options, method in (("default", [], ZIP_STORED), ("stored", ["--zip-method", "stored"], ZIP_STORED),
                                     ("packed", ["--zip-method", "deflate-9"], ZIP_DEFLATED)):
            target = self.root / key / (NAME + ".zip")
            result = self.invoke(target, "windows", *options)
            self.assertEqual(result.returncode, 0, result.stderr)
            files = {**self.files, "manifest.json": (self.stage / "manifest.json").read_bytes()}
            content = (self.stage / "release-manifest.json").read_bytes()
            if baseline is None:
                baseline = content
            self.assertEqual(content, baseline)
            self.assertEqual(json.loads(content)["archive"], target.name)
            self.assertEqual(target.read_bytes(), reference({**files, "release-manifest.json": content}, method))
            report = json.loads(result.stdout)
            self.assertEqual(report["sha256"], sha256(target.read_bytes()).hexdigest())
            if method == ZIP_DEFLATED:
                self.assertEqual(report["zip_method"], "deflate-9")
                self.assertEqual(report["python"], sys.version.split()[0])
                self.assertEqual(report["zlib_runtime"], zlib.ZLIB_RUNTIME_VERSION)
                self.assertEqual(report["zlib_build"], zlib.ZLIB_VERSION)
            else:
                self.assertEqual(set(report), {"archive", "sha256"})

    def test_streams_across_chunks_and_never_includes_its_output(self):
        path = "lib/cgpui_ui.lib"
        self.files[path] *= 30
        (self.stage / path).write_bytes(self.files[path])
        target = self.root / "archive.zip"
        for method, kind in (("stored", ZIP_STORED), ("deflate-9", ZIP_DEFLATED)):
            with patch.object(Path, "read_bytes", side_effect=AssertionError("whole file read")):
                ARCHIVE.write_zip(target, self.stage, NAME, EPOCH, method=method)
            self.assertEqual(target.read_bytes(), reference(self.files, kind))
        with self.assertRaises(ValueError):
            ARCHIVE.write_zip(self.stage / path, self.stage, NAME, EPOCH)
        self.assertEqual((self.stage / path).read_bytes(), self.files[path])
        old = target.read_bytes()
        with self.assertRaises(ValueError):
            ARCHIVE.write_zip(target, self.stage, NAME, EPOCH, method="unknown")
        self.assertEqual(target.read_bytes(), old)

    def test_cli_rejects_invalid_or_non_windows_method_before_writes(self):
        receipt = self.stage / "release-manifest.json"
        receipt.write_bytes(b"keep")
        for platform, methods in (("windows", ["deflate-6"]), ("linux", ["stored", "deflate-9"]),
                                  ("macos", ["stored", "deflate-9"])):
            for method in methods:
                with self.subTest(platform=platform, method=method):
                    target = self.root / "not-written" / ("sdk.zip" if platform == "windows" else "sdk.tar.gz")
                    result = self.invoke(target, platform, "--zip-method", method)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertEqual(receipt.read_bytes(), b"keep")
                    self.assertFalse(target.parent.exists())


if __name__ == "__main__":
    unittest.main()
