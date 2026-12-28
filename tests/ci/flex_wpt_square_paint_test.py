"""Adversarial checks for native drawing-order evidence."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, square_boxes, square_paint


class PaintTests(unittest.TestCase):
    def setUp(self):
        nodes = [dict(tag="div", text="", attrs={}, parent=p) for p in (-1, 0, 0)]
        styles = [{"display": "flex", "width": "40px", "height": "30px"},
                  {"background-color": "rgb(0, 128, 0)", "z-index": "1"},
                  {"background-color": "rgb(255, 0, 0)", "position": "absolute"}]
        boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {})
        self.case = dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 40, 30, 32768]])
        square_paint.prepare(self.case)
        self.red = "0 0 40 30 16711680 0"
        self.green = "0 0 40 30 32768 0"

    def check(self, *draws):
        answer = "40 30 2 " + " ".join(draws)
        return evaluate.compare(self.case, [("ok", answer)])["status"]

    def test_stack_is_the_observed_order(self):
        self.assertEqual(self.check(self.red, self.green), "passed")
        self.assertEqual(self.check(self.green, self.red), "failed")
        copy = deepcopy(self.case)
        copy["expected"][0][4] = 0
        self.assertEqual(protocol.requests(copy), protocol.requests(self.case))
        self.assertTrue(protocol.requests(copy)[0].startswith("paint "))

    def test_transparent_image_is_not_a_styled_block(self):
        nodes = [dict(tag="div", text="", attrs={}, parent=-1),
                 dict(tag="img", text="", attrs={}, parent=0, image=dict(image_width=1, image_height=1))]
        styles = [{"display": "flex"}, {"overflow-x": "clip", "overflow-y": "clip"}]
        boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {1: None})
        case = dict(kind="square", boxes=boxes, layers=layers)
        square_paint.prepare(case)
        self.assertTrue(protocol.requests(case)[0].startswith("layout "))

    def test_clipped_spill_and_invalid_evidence(self):
        self.assertEqual(self.check("0 0 41 30 16711680 0", self.green), "failed")
        self.assertEqual(self.check("0 0 41 30 16711680 1 0 0 40 30", self.green), "passed")
        for invalid in ("", self.green, self.red + " 0", "0 nan 40 30 16711680 0",
                        "0 0 -1 30 16711680 0", "0 0 40 30 16777216 0", "0 0 40 30 16711680 1"):
            with self.assertRaises(ValueError):
                self.check(self.green, invalid)
