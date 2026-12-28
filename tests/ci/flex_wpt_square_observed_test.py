"""Native relayout and border draws must agree with the previous layout gate."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, square_boxes, square_paint


def fixture(border=False):
    nodes = [dict(tag="div", text="", attrs={}, parent=p) for p in (-1, 0)]
    styles = [{"display": "flex", "width": "40px", "height": "30px"},
              {"background-color": "rgb(0, 128, 0)"}]
    if border:
        for side in ("left", "top", "bottom", "right"):
            styles[1]["border-" + side + "-width"] = "3px"
            styles[1]["border-" + side + "-color"] = "rgb(0, 128, 0)"
            styles[1]["border-" + side + "-style"] = "solid"
    boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {})
    case = dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 40, 30, 32768]])
    if not border:
        case["before"] = [dict(boxes[0], width=20)]
        case["during"] = [[dict(boxes[0], width=35)]]
    square_paint.prepare(case)
    return case


def check(case, draw, steps=2, width=40):
    answer = f"{steps} 0 0 40 30 0 0 {width} 30|40 30 1 0 0 {draw}"
    return evaluate.compare(case, [("ok", answer)])


class ObservedTests(unittest.TestCase):
    def test_relayout_needs_every_stage_and_two_comparisons(self):
        case = fixture()
        request, = protocol.requests(case)
        self.assertTrue(request.startswith("paint observed relayout 2 "))
        self.assertLess(request.index("width 20"), request.index("width 35"))
        self.assertLess(request.index("width 35"), request.index("width 40"))
        altered = deepcopy(case)
        altered["expected"][0][2] = 39
        self.assertEqual(protocol.requests(altered), [request])
        draw = "40 30 32768 0"
        self.assertEqual(check(case, draw)["relayout_steps"], 2)
        self.assertEqual(check(case, draw)["status"], "passed")
        self.assertEqual(check(case, draw, width=39)["status"], "failed")
        result = check(case, "39 30 32768 0")
        self.assertEqual(result["layout_ink"]["status"], "passed")
        self.assertEqual(result["differing_pixels"], 30)
        for missing in [0, 1, 3]:
            with self.assertRaises(ValueError):
                check(case, draw, steps=missing)

    def test_stroke_cannot_be_forged_by_a_matching_fill(self):
        case = fixture(border=True)
        request, = protocol.requests(case)
        self.assertIn("border_ink 32768", request)
        self.assertTrue(request.startswith("paint observed "))
        self.assertEqual(check(case, "40 30 B 3 32768 32768 0", 0)["status"], "passed")
        for fake in ["32768", "B 2 32768 32768", "B 3 32768 -1", "B 3 0 32768"]:
            with self.assertRaises(ValueError):
                check(case, "40 30 " + fake + " 0", 0)
        result = check(case, "40 30 B 3 32768 32768 1 0 0 39 30", 0)
        self.assertEqual(result["differing_pixels"], 30)

    def test_stroke_without_fill_keeps_center_transparent(self):
        edges = dict.fromkeys(("left", "top", "right", "bottom"), (3, 0))
        ink = [dict(fill=None, edges=edges)]
        _, _, spans = square_paint.decode(ink, "40 30 1 0 0 40 30 B 3 0 -1 0")
        self.assertEqual(sum(w*h for x, y, w, h, color in spans), 40*30 - 34*24)
        self.assertFalse(any(x <= 20 < x+w and y <= 15 < y+h for x, y, w, h, color in spans))
        for invalid in ["4 30 B 3 0 -1", "40 30 B nan 0 -1", "40 30 B 3 0 0"]:
            with self.assertRaises(ValueError):
                square_paint.decode(ink, "40 30 1 0 0 " + invalid + " 0")

    def test_nonuniform_border_uses_native_solid_spans(self):
        ink = [dict(fill=None, edges={"left": (4, 0), "right": (3, 0)})]
        _, _, spans = square_paint.decode(ink, "40 30 2 36 0 3 30 0 0 0 0 4 30 0 0")
        self.assertEqual(spans[0], [36, 0, 3, 30, 0])  # not the inferred x=37
        with self.assertRaises(ValueError):
            square_paint.decode(ink, "40 30 1 0 0 7 30 0 0")

    def test_plain_overflow_layers_need_no_border_descriptor(self):
        ink = [dict(fill=255, clip=True), dict(fill=None)]
        _, _, spans = square_paint.decode(ink, "4 3 1 0 0 5 3 255 1 0 0 4 3")
        self.assertEqual(spans, [[0, 0, 4, 3, 255]])
