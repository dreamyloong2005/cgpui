"""A tentative reference mismatch alone must never waive the native check."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import canvas_proof, outer_cb_proof, corpus


class TentativeTest(unittest.TestCase):
    def test_canvas_requires_collapsed_geometry_and_visible_noncyclic_control(self):
        side = 200
        data = [("ok", x) for x in ("0px", "0 0 784 0 0 0 0 0 :"+" 0"*16, "",
                                    "200px", "0 0 784 200 0 0 100 100 :"+" 0"*16,
                                    "0 0 100 100 0 128 0")]
        self.assertTrue(canvas_proof.measured(side, data))
        for i in range(len(data)):
            for bad in [("ok", "bad"), ("error", data[i][1])]:
                self.assertFalse(canvas_proof.measured(side, data[:i]+[bad]+data[i+1:]))

    def test_overflow_limit_is_not_the_static_rectangle(self):
        # 25px block at zero, Grid content [3,28] has static center 15.5.
        # The 19px symmetric IMCB is [6,25]. 35px cannot fit even in [0,25].
        self.assertEqual(outer_cb_proof.safe_axis(25, 3, 25, 35, "center"), (0, [6,25]))
        self.assertEqual(outer_cb_proof.safe_axis(25, 3, 25, 21, "center"), (4, [6,25]))
        self.assertEqual(outer_cb_proof.safe_axis(25, 3, 25, 9, "center"), (11, [6,25]))
        self.assertEqual(outer_cb_proof.safe_axis(50, 7, 30, 50, "start"), (0, [7,50]))
        self.assertEqual(outer_cb_proof.safe_axis(200, 2, 30, 45, "end"), (0, [0,32]))

    def test_reviewed_comparisons_fail_closed(self):
        grid = corpus.CACHE / "upstream" / corpus.GRID
        if not grid.exists():
            self.skipTest("no cache")
        for name in outer_cb_proof.PIN:
            vertical = "002." in name
            case = outer_cb_proof.panel(name, vertical, 1)
            self.assertTrue(outer_cb_proof.verify(grid,[case]))
            for field in ("actual", "expected_rectangles", "reference_case", "children"):
                self.assertFalse(outer_cb_proof.verify(grid,[case | {field: []}]))
            self.assertFalse(outer_cb_proof.verify(grid,[case | {"native_error": True}]))
        with patch.object(canvas_proof.protocol, "run", return_value=[]) as native:
            for name in canvas_proof.PIN:
                case = canvas_proof.panel(name, 1)
                self.assertFalse(canvas_proof.verify(grid, [case | {"actual": [[0]*7]}]))
                self.assertFalse(canvas_proof.verify(grid, [case | {"error": "paint"}]))
                native.assert_not_called()
                self.assertFalse(canvas_proof.verify(grid,[case]))
                self.assertEqual(len(native.call_args.args[0]),6)
                native.reset_mock()


if __name__ == "__main__":
    unittest.main()
