"""Compare a verified SDK install, not a rebuilt or unverified subset."""

from copy import deepcopy
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_stage import relocate
from sdk_package_provenance import sha256
from sdk_zip_benchmark import ARCHIVE, measure


class ZipBenchmark(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix="SDK matrix "))).resolve()
        self.matrix, self.out = self.root / "matrix", self.root / "output"
        self.report = dict(schema_version=1, origin=dict(platform="windows"), variants={})
        for name in ("base", "offscreen"):
            folder = self.matrix / name
            headers = folder / "stage/include/cgpui"
            headers.mkdir(parents=True)
            (headers / "字.hpp").write_bytes(b"#pragma once\n")
            (folder / "stage/common.lib").write_bytes(b"object " * 1000)
            if name == "offscreen":
                (folder / "stage/optional.lib").write_bytes(b"offscreen " * 100)
            _, receipt = relocate(folder / "stage", folder, True)
            self.report["variants"][name] = receipt
            # Only installed files should be consumed after the round trip.
            (folder / "stage/common.lib").write_bytes(b"not an input")
        self.receipt = self.matrix / "offscreen.json"
        self.receipt.write_text(json.dumps(self.report))

    def test_even_pairs_and_exact_default_hash(self):
        result = measure(self.matrix, self.out, 2)
        self.assertEqual(json.loads((self.out / "benchmark.json").read_bytes()), result)
        self.assertEqual(result["matrix_sha256"], sha256(self.receipt))
        for name, receipt in self.report["variants"].items():
            variant = result["variants"][name]
            self.assertEqual(variant["extracted_bytes"], receipt["extracted_bytes"])
            self.assertEqual(variant["files"], len(receipt["files"]))
            self.assertEqual(variant["archives"]["stored"]["archive_sha256"], receipt["archive_sha256"])
            self.assertEqual([row["method"] for row in variant["samples"]],
                             ["stored", "deflate-9", "deflate-9", "stored"])
            self.assertEqual([row["pair"] for row in variant["samples"]], [0, 0, 1, 1])
            for method, data in variant["archives"].items():
                archive = self.out / name / (method + ".zip")
                self.assertEqual(sha256(archive), data["archive_sha256"])
                self.assertEqual(archive.stat().st_size, data["archive_bytes"])
            self.assertEqual(len(list((self.out / name).iterdir())), 2)
        with self.assertRaises(FileExistsError):
            measure(self.matrix, self.out, 2)

    def test_reject_unbalanced_pairs_nested_outputs_and_receipt_changes(self):
        for pairs in (0, 1, 3, 18):
            with self.assertRaises(ValueError):
                measure(self.matrix, self.out, pairs)
        with self.assertRaises(ValueError):
            measure(self.matrix, self.matrix / "new", 2)
        for field in ("archive_sha256", "extracted_bytes"):
            changed = deepcopy(self.report)
            changed["variants"]["offscreen"][field] = 0
            self.receipt.write_text(json.dumps(changed))
            with self.assertRaises(ValueError):
                measure(self.matrix, self.out, 2)
            self.assertFalse(self.out.exists())

    def test_reject_changed_install_before_output(self):
        (self.matrix / "offscreen/Local SDK/optional.lib").write_bytes(b"otherfile " * 100)
        with self.assertRaises(ValueError):
            measure(self.matrix, self.out, 2)
        self.assertFalse(self.out.exists())

    def test_no_report_if_second_zip_differs(self):
        write = ARCHIVE.write_zip
        seen = set()

        def changed(path, *args, method):
            write(path, *args, method=method)
            if method in seen:
                with path.open("ab") as stream:
                    stream.write(b"extra")
            seen.add(method)

        with patch.object(ARCHIVE, "write_zip", changed), self.assertRaisesRegex(ValueError, "Repeated ZIP"):
            measure(self.matrix, self.out, 2)
        self.assertFalse((self.out / "benchmark.json").exists())


if __name__ == "__main__":
    unittest.main()
