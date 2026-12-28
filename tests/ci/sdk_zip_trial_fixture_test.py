"""The local ZIP trial must change storage only, never its SDK inputs."""

from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
import warnings
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_stage import PACKER, relocate
from sdk_zip_trial import compress


class ZipTrial(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix="SDK trial ")))
        stage = self.root / "stage"
        # A longer match history distinguishes level 9 from the default even on small fixtures.
        symbols = b"".join(f"symbol-{i % 1221:04}-namespace-{i % 71:03}\n".encode() for i in range(3000))
        for name, data in (("include/cgpui/图.hpp", b"#pragma once\n"), ("bin/sample.exe", b"sample"),
                           ("lib/cgpui_ui.lib", symbols)):
            path = stage / name
            path.parent.mkdir(parents=True)
            path.write_bytes(data)
        _, self.receipt = relocate(stage, self.root, True)
        self.source, self.dest = self.root / "local.zip", self.root / "trial.zip"

    def test_reproducible_level_nine_round_trip_without_mutating_inputs(self):
        original, receipt = self.source.read_bytes(), deepcopy(self.receipt)
        result = compress(self.source, self.dest, self.receipt)
        second = self.root / "again.zip"
        compress(self.source, second, self.receipt)
        data = self.dest.read_bytes()
        self.assertEqual(self.source.read_bytes(), original)
        self.assertEqual(self.receipt, receipt)
        self.assertEqual(data, second.read_bytes())
        self.assertEqual(result["archive_bytes"], len(data))
        self.assertEqual(result["archive_sha256"], sha256(data).hexdigest())
        self.assertEqual(result["saved_bytes"], len(original) - len(data))
        self.assertGreater(result["saved_bytes"], 0)
        with ZipFile(self.source) as before, ZipFile(self.dest) as after:
            self.assertEqual(before.namelist(), after.namelist())
            for old, new in zip(before.infolist(), after.infolist(), strict=True):
                self.assertEqual((old.compress_type, new.compress_type), (ZIP_STORED, ZIP_DEFLATED))
                for key in ("date_time", "external_attr", "create_system", "comment", "extra", "CRC", "file_size"):
                    self.assertEqual(getattr(old, key), getattr(new, key))
                self.assertEqual(new.compress_size, len(zlib.compress(before.read(old), 9, -15)))
            after.extractall(self.root / "unpacked")
        self.assertEqual(PACKER.file_entries(self.root / "unpacked/Local SDK"), receipt["files"])

    def test_refuse_overwrite(self):
        self.dest.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            compress(self.source, self.dest, self.receipt)
        self.assertEqual(self.dest.read_bytes(), b"keep")

    def rejected(self, source, receipt):
        with self.assertRaises(ValueError):
            compress(source, self.dest, receipt)
        self.assertFalse(self.dest.exists())

    def test_receipt_drift(self):
        for key in ("archive_bytes", "extracted_bytes", "archive_sha256", "size", "sha256", "path"):
            receipt = deepcopy(self.receipt)
            target = receipt if key in receipt else receipt["files"][0]
            if key.endswith("sha256"):
                target[key] = "0" * 64
            else:
                target[key] += 1 if isinstance(target[key], int) else "x"
            with self.subTest(key=key):
                self.rejected(self.source, receipt)
        files = self.receipt["files"]
        for wrong in (files[1:], files + files[:1]):
            self.rejected(self.source, dict(self.receipt, files=wrong))

    def test_corruption_even_with_updated_archive_digest(self):
        data = self.source.read_bytes()
        source = self.root / "broken.zip"
        for broken in (data[:-32], data.replace(b"#pragma once", b"#pragma xxxx")):
            source.write_bytes(broken)
            self.rejected(source, dict(self.receipt, archive_bytes=len(broken),
                                       archive_sha256=sha256(broken).hexdigest()))

    def test_reject_bad_members_even_if_receipt_agrees(self):
        source = self.root / "invalid.zip"
        cases = [(path,) for path in ("../x", "/x", "a//x", "./x", "a\\x", "C:/x", "x.", "x ")]
        for names in cases + [("x", "x"), ("X", "x"), ("z", "a"), ("link",), ("packed",), ("other",)]:
            files = []
            with warnings.catch_warnings(), ZipFile(source, "w") as package:
                warnings.simplefilter("ignore", UserWarning)
                for name in names:
                    entry = ZipInfo(("Other/" if name == "other" else "Local SDK/") + name, (2024, 1, 1, 0, 0, 0))
                    entry.create_system = 3
                    entry.external_attr = (0o120777 if name == "link" else 0o644) << 16
                    entry.compress_type = ZIP_DEFLATED if name == "packed" else ZIP_STORED
                    package.writestr(entry, b"fixture")
                    files.append(dict(path=name, size=7, sha256=sha256(b"fixture").hexdigest()))
            receipt = dict(files=files, extracted_bytes=7 * len(files), archive_bytes=source.stat().st_size,
                           archive_sha256=sha256(source.read_bytes()).hexdigest())
            with self.subTest(names=names):
                self.rejected(source, receipt)


if __name__ == "__main__":
    unittest.main()
