"""One durable copy of the complete raw/assessment pair for each distinct run."""
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import report


class ReportStoreTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.path = self.root / "grid result.json"
        self.side = self.root / "grid result.grid-1-2.json"
        self.cases = [dict(id=0, file="test.html", status="failed", kind="resolved",
                           expected=["none"], actual="110px", line=7)]
        self.review = dict(summary=dict(accepted=False, coverage_errors=[]), unadapted=[],
                           blockers=self.cases, draft_differences=[], reference_content=[], conflicts=[])

    def write(self):
        with patch("sys.stdout", new_callable=StringIO) as out:
            report.write(self.path, {}, self.cases, {"full_inventory_accepted": False}, self.review)
        return out.getvalue()

    def test_distinct_versions_not_overwritten(self):
        text = self.write()
        [first] = self.root.glob("grid-1-2-*.zip")
        data = first.read_bytes()
        self.assertIn(str(first), text)
        self.assertEqual(first.stem, "grid-1-2-" + sha256(data).hexdigest())
        with ZipFile(first) as bundle:
            self.assertEqual(bundle.namelist(), [self.path.name, self.side.name])
            for path in self.path, self.side:
                self.assertEqual(bundle.read(path.name), path.read_bytes())
        self.write()
        self.assertEqual(list(self.root.glob("*.zip")), [first])
        # Even if only evidence changes and the raw bytes are identical.
        self.review["blockers"] = [dict(self.cases[0], diagnosis={"rule": "x", "issue": "y"})]
        self.write()
        self.assertEqual(len(list(self.root.glob("*.zip"))), 2)
        self.assertEqual(first.read_bytes(), data)

    def test_both_members_come_from_staged_bytes(self):
        replace = Path.replace

        def concurrent_replace(source, target):
            result = replace(source, target)
            if target in (self.path, self.side):
                target.write_bytes(b'{"later":true}')
            return result

        with patch.object(Path, "replace", concurrent_replace):
            self.write()
        [archive] = self.root.glob("*.zip")
        with ZipFile(archive) as bundle:
            raw = bundle.read(self.path.name)
            review = json.loads(bundle.read(self.side.name))
        self.assertEqual(review["raw_sha256"], sha256(raw).hexdigest())
        self.assertEqual(review["blockers"], json.loads(raw)["cases"])
        self.assertEqual(review["blockers"], self.cases)

    def test_invalid_assessment_cannot_publish_a_partial_pair(self):
        self.write()
        before = {p: p.read_bytes() for p in self.root.iterdir()}
        self.cases[0]["actual"] = "120px"
        self.review["conflicts"] = [float("nan")]
        with self.assertRaises(ValueError):
            self.write()
        self.assertEqual(before, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_existing_corrupt_bundle_is_never_reused(self):
        self.write()
        [archive] = self.root.glob("*.zip")
        archive.write_bytes(b"truncated")
        with self.assertRaisesRegex(ValueError, "damaged Grid report archive"):
            self.write()
        self.assertEqual(archive.read_bytes(), b"truncated")

    def test_storage_is_independent_of_gate_policy(self):
        source = ROOT / "scripts/dev/grid_wpt_support"
        store = (source / "report_store.py").read_text(encoding="utf8")
        self.assertIn("ZipFile", store)
        self.assertNotIn("accepted", store)
        self.assertNotIn("ZipFile", (source / "report.py").read_text(encoding="utf8"))
