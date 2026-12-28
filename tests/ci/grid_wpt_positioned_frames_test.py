"""Preserve positioning relative to an external CSS containing block."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import positioned_frames as frames, reftest


class FrameTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(parent=i-1, tag="div", line=i+10, text="") for i in range(3)]
        wrapper = dict(position="relative", width="100px", height="40px")
        for side in ("top", "right", "bottom", "left"):
            wrapper["border-" + side + "-width"] = "3px"
            wrapper["border-" + side + "-style"] = "solid"
        grid = {"display": "grid", "width": "30px", "height": "20px", "padding-left": "2px",
                "margin-right": "7px", "margin-left": "6px", "margin-top": "5px"}
        child = {"width": "10px", "height": "8px", "position": "absolute",
                 "background-color": "rgb(0, 128, 128)"}
        self.test = [wrapper, grid, {**child, "justify-self": "safe end"}]
        self.ref = [wrapper, grid, {**child, "right": "0px"}]

    def run_pair(self):
        case, = frames.requests(self.nodes, self.test, self.nodes, self.ref, "ref.html")
        return case

    def test_horizontal_and_vertical_origins(self):
        self.assertTrue(frames.matches(self.nodes, self.test))
        for mode, dx in (("horizontal-tb", 6), ("vertical-rl", 61)):
            for s in self.test + self.ref:
                s["writing-mode"] = mode
            case = self.run_pair()
            for query in (case, case["reference_case"]):
                child, = query["children"]
                self.assertNotIn("viewport_cb", child)
                self.assertEqual((child["cb_x"], child["cb_y"]), (-dx, -5))
                self.assertEqual((child["cb_width"], child["cb_height"]), (100, 40))
                self.assertEqual(query["context"]["shift_x"], 67+dx)
                self.assertEqual(query["context"]["shift_y"], 72)
                self.assertEqual(len(query["backdrop"]), 4)
            self.assertEqual(case["reference_case"]["children"][0]["right"], 0)
            self.assertNotIn("right", case["children"][0])
            self.assertIn("safe end", case["children"][0]["declarations"])

    def test_wrapper_painted_on_both_sides(self):
        case = self.run_pair()
        paint = "75 80 10 8 0 128 128"
        self.assertEqual(reftest.compare(case, paint, [("ok", paint)])["status"], "passed")
        for actual, ref in (("", paint), (paint, ""), (paint, "75 79 10 8 0 128 128")):
            self.assertEqual(reftest.compare(case, actual, [("ok", ref)])["status"], "failed")

    def test_ambiguous_contexts_never_pass(self):
        for index, change in ((0, {"position": "static"}), (0, {"padding-top": "7px"}),
                              (1, {"width": "50%"}), (1, {"position": "relative"}),
                              (1, {"transform": "none"}), (2, {"margin-top": "-8px"})):
            self.setUp()
            self.test[index].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.run_pair()
        self.setUp()
        self.ref = self.test
        with self.assertRaisesRegex(ValueError, "indistinguishable"):
            self.run_pair()

    def test_ownership(self):
        self.assertLessEqual(len(Path(frames.__file__).read_text().splitlines()), 140)


if __name__ == "__main__":
    unittest.main()
