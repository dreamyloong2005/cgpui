"""The two interpretations of #6057 are not an automatic WPT exemption."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import corpus, mixed_baseline_proof as proof

GRID = corpus.CACHE / "upstream" / corpus.GRID


class MixedBaselineProof(unittest.TestCase):
    def test_geometric_consequences(self):
        # RTL horizontal self-end is left. If the reference shares the
        # Grid's vertical-lr last baseline, use the synthesized left border.
        for fixed, baseline in ((False, 59), (True, 77)):
            for shared in (False, True):
                rects = proof._model(fixed, shared)
                self.assertEqual(len(rects), 46)
                self.assertEqual(rects[18], [baseline if shared else 2, 106, 12, 22, 0, 255, 0])
                self.assertEqual(rects[9][0]+30+6, baseline)
                self.assertEqual(rects[16][0]+15+3, baseline)
                self.assertEqual(rects[0][2], 126 if fixed else 108)

    @unittest.skipUnless((GRID / next(iter(proof.PIN))).exists(), "requires cached WPT")
    def test_no_waivers_or_partial_explanations(self):
        for name in proof.PIN:
            data = (GRID / name).read_bytes()
            other = (GRID / name.replace(".html", "-ref.html")).read_bytes()
            panel = proof._panel(name, data, other)
            row = panel | dict(id=1)
            original = deepcopy(row)
            self.assertEqual(row["differing_pixels"], 528)
            self.assertTrue(proof.diagnose(GRID, [row])[1]["unresolved"])
            self.assertEqual(row, original)
            self.assertFalse(proof._panel(name, data, other+b"\n"))
            for change in ({"line": 0}, {"error": "err"}, {"status": "unsupported"},
                           {"differing_pixels": 12}, {"first_difference": None}):
                self.assertFalse(proof.diagnose(GRID, [row | change]))
            for field in ("actual", "expected_rectangles"):
                bad = deepcopy(row)
                bad[field][-1][0] += 1
                self.assertFalse(proof.diagnose(GRID, [bad]))
