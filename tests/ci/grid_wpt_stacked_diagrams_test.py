"""Vertically stacked reftests require independent, non-overlapping frames."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import reftest, stacked_diagrams as stacked


class StackTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(parent=p, text="", tag="div", line=i+1)
                      for i, p in enumerate([-1, 0, -1, 2])]
        base = {"background-color": "rgb(0, 128, 0)", "margin-bottom": "5px",
                "width": "25px", "height": "10px"}
        child = {"background-color": "rgb(255, 0, 0)", "width": "10px", "height": "10px"}
        grid = {**base, "display": "grid", "grid-template-columns": "repeat(auto-fit, 10px)"}
        self.test = [grid.copy(), child, grid.copy(), child]
        self.ref = [base.copy(), child, base.copy(), child]

    def requests(self):
        return stacked.requests(self.nodes, self.test, self.nodes, self.ref, "ref", False)

    def test_all_pairs_are_local(self):
        self.assertTrue(stacked.matches(self.nodes, self.test))
        a, b = self.requests()
        self.assertEqual((a["stack_tile"], b["stack_tile"]), (0, 1))
        self.assertEqual((a["line"], b["line"]), (1, 3))
        self.assertEqual(a["expected_rectangles"], b["expected_rectangles"])
        self.assertNotIn("margin_bottom", a["context"])
        ok = "0 0 25 10 0 128 0 0 0 10 10 255 0 0"
        self.assertEqual(reftest.compare(a, ok)["status"], "passed")
        for bad in ("", ok.replace("25", "24"), ok + " 0 10 1 1 255 255 255"):
            self.assertEqual(reftest.compare(a, bad)["status"], "failed")

    def test_ambiguous_vertical_flow_never_passes(self):
        for change in ({"margin-bottom": "6px"}, {"float": "left"}, {"margin-left": "5px"},
                       {"top": "1px"}, {"background-color": "transparent"}):
            self.setUp()
            self.ref[2].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.requests()
        self.setUp()
        self.ref = self.test
        with self.assertRaisesRegex(ValueError, "indistinguishable"):
            self.requests()

    def test_native_commands_not_rounded(self):
        self.ref[0]["display"] = "grid"
        pair, _ = self.requests()
        text = "0 0 25 10 0 128 0 0 0 0.166666672 10 255 0 0"
        actual = reftest.compare(pair, text, [("ok", text)])
        self.assertEqual(actual["comparison"], "identical native paint commands")
        self.assertEqual(actual["status"], "passed")
        for other in (text.replace("672", "671"), text + " 0 10 5 1 255 0 0"):
            self.assertNotEqual(reftest.compare(pair, text, [("ok", other)])["status"], "passed")
        blank = text + " 0 0 25 10 255 255 255"
        self.assertNotEqual(reftest.compare(pair, blank, [("ok", blank)])["status"], "passed")

    def test_ownership(self):
        self.assertLessEqual(len(Path(stacked.__file__).read_text().splitlines()), 150)


if __name__ == "__main__":
    unittest.main()
