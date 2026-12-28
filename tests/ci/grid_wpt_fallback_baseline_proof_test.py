"""Check orthogonal first-baseline fallback against all exported coordinates."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import corpus, fallback_baseline_proof as proof

GRID = corpus.CACHE / "upstream" / corpus.GRID


class FallbackBaselineProof(unittest.TestCase):
    def test_first_is_self_start(self):
        query = proof._layout([(150, 100), (75, 50), (100, 75)], (20, 10))
        self.assertEqual(query["actual"], [
            0, 0, 150, 245, 0, 0, 20, 10, 0, 10, 150, 225,
            0, 10, 150, 100, 0, 110, 75, 50, 50, 160, 100, 75, 0, 235, 20, 10])
        wide = proof._layout([(130, 120), (80, 55), (190, 75)], (10, 15))
        self.assertEqual(wide["actual"][12:24], [60, 15, 130, 120, 0, 135, 80, 55, 0, 190, 190, 75])

    @unittest.skipUnless((GRID / proof.NAME).exists(), "requires cached WPT")
    def test_reject_partial_or_unrelated_differences(self):
        source = (GRID / proof.NAME).read_bytes()
        cases = list(proof._panels(source))
        self.assertEqual(len(cases), 2)
        for i, panel in enumerate(cases):
            row = panel | dict(id=i)
            original = deepcopy(row)
            self.assertIn(i, proof.verify(GRID, [row]))
            self.assertEqual(row, original)
            for key in ("check_layout", "checks", "differences", "used_edges", "wpt_messages"):
                self.assertFalse(proof.verify(GRID, [row | {key: row[key][:-1]}]))
            for change in (dict(error="err"), dict(status="unsupported"), dict(line=0)):
                self.assertFalse(proof.verify(GRID, [row | change]))
            for coord in range(len(row["actual"])):
                bad = deepcopy(row)
                bad["actual"][coord] += 1
                self.assertFalse(proof.verify(GRID, [bad]))
            bad = deepcopy(row)
            bad["children"][1]["children"][1]["declarations"] = "align-self:baseline"
            self.assertFalse(proof.verify(GRID, [bad]))
        self.assertEqual(list(proof._panels(source+b"\n")), [])
