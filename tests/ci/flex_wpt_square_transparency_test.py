"""Transparent content still needs a native image draw and real background."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, square_boxes, square_paint, square_transparency


def fixture(hidden=False):
    nodes = [dict(tag="div", text="", attrs={}, parent=-1),
             dict(tag="img", text="", attrs={}, parent=0, image=dict(image_width=3, image_height=2),
                  image_source="opaque" if hidden else "transparent")]
    styles = [{"display": "flex", "width": "30px", "height": "20px"},
              {"width": "30px", "height": "20px", "overflow-x": "clip", "overflow-y": "clip"}]
    if hidden:
        styles[1]["opacity"] = "0"
    styles[0 if hidden else 1]["background-color"] = "rgb(0, 128, 0)"
    boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {1: 16711680 if hidden else None})
    case = dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 30, 20, 32768]])
    square_paint.prepare(case)
    return case


def check(case, *commands):
    raw = f"0 0 30 20 0 0 30 20|30 20 {len(commands)} " + " ".join(commands)
    return evaluate.compare(case, [("ok", raw)])


class TransparentTests(unittest.TestCase):
    background = "0 0 30 20 32768 0"
    clear = "0 0 30 20 I 1 3 2 1 0 0 30 20"
    hidden = "0 0 30 20 Z 1 3 2 1 0 0 30 20"

    def test_unknown_or_nonempty_resources_do_not_become_invisible(self):
        blank = dict(text="", image=dict(image_width=3, image_height=2))
        nodes = [dict(blank, tag="img"), dict(blank, tag="img"),
                 dict(blank, tag="canvas"), dict(blank, tag="canvas", offsets=[0]),
                 dict(blank, tag="svg", empty_svg=True), dict(blank, tag="svg", empty_svg=True, svg_rect=True)]
        square_transparency.annotate([nodes], {0: None})
        self.assertEqual([n.get("image_source") for n in nodes],
                         ["transparent", None, "blank-canvas", None, "blank-svg", None])
        with self.assertRaises(ValueError):
            square_transparency.attach(nodes[0], {}, {}, {"fill": 123}, 123)

    def test_transparent_resource_does_not_repaint_the_css_fill(self):
        case = fixture()
        query, = protocol.requests(case)
        self.assertTrue(query.startswith("paint image "))
        self.assertIn("image_background 32768", query)
        result = check(case, self.background, self.clear)
        self.assertEqual(result["status"], "passed")
        self.assertIsNone(result["image_draw"]["rgb"])
        self.assertEqual(len(result["actual"]), 1)
        spill = check(case, "0 0 29 20 32768 0", self.clear)
        self.assertEqual(spill["differing_pixels"], 20)
        self.assertEqual(spill["layout_ink"]["status"], "passed")
        for wrong in [(self.clear,), (self.background,), (self.background, self.hidden),
                      (self.background, "0 0 30 20 I 1 3 2 0"), (self.background, self.clear[2:]),
                      (self.background, self.clear.replace("0 0 30", "0 0 29", 1))]:
            with self.assertRaises(ValueError):
                check(case, *wrong)

    def test_hidden_opaque_source_needs_zero_composed_opacity(self):
        case = fixture(hidden=True)
        query, = protocol.requests(case)
        self.assertIn("image_opacity 0", query)
        self.assertNotIn("16711680", query)
        result = check(case, self.background, self.hidden)
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["image_draw"]["opacity"], 0)
        self.assertEqual(result["image_draw"]["rgb"], 16711680)
        for draws in [(self.background,), (self.background, self.clear), (self.hidden,)]:
            with self.assertRaises(ValueError):
                check(case, *draws)
