from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import inline_strips as strips, reftest


class InlineStripsTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", parent=p, text="", attrs={}, line=i+1, space_before=True)
                      for i, p in enumerate((-1, 0, 1, -1, 3, 4))]
        self.styles = [dict(display="inline-grid", **{"font-size": "10px"}),
                       {"display": "grid", "grid-template-columns": "subgrid [x]"},
                       {"grid-column-start": "x", "background-color": "rgb(1, 2, 3)"}] * 2
        font = {"font-family": "monospace", "font-size": "10px", "line-height": "10px"}
        self.wrapper = (font, dict(font, **{"margin-" + k: "0px" for k in ("right", "bottom", "top", "left")}))
        self.reference = [dict(s, **{"grid-column-start": "1"}) if "grid-column-start" in s
                          else dict(s) for s in self.styles]

    def pair(self):
        return strips.pair(self.nodes, self.styles, self.nodes, self.reference, "ref", True,
                           [self.wrapper, self.wrapper])

    def test_frame_count_geometry_and_paint_are_mandatory(self):
        row = self.pair()
        ink = ":0 0 10 10 1 2 3\n"
        first, second = "0 0 10 10" + ink, "16 0 10 10" + ink
        data = first + second
        match = [("ok", data)]
        self.assertEqual(reftest.compare(row, data, match)["status"], "passed")
        for other in (first, data + first, second + first, data.replace("16 ", "17 "),
                      data.replace("1 2 3", "1 2 4"), data.replace("16 ", "nan "), data.replace(":0", ":1")):
            self.assertEqual(reftest.compare(row, other, match)["status"], "failed")

    def test_refuse_indistinguishable_or_nonatomic_panels(self):
        self.reference[2] = self.styles[2]
        with self.assertRaises(ValueError):
            self.pair()
        self.reference[2] = self.reference[5]
        self.nodes[3]["space_before"] = False
        with self.assertRaises(ValueError):
            self.pair()
        self.nodes[3]["space_before"] = True
        self.nodes[5]["text"] = "lost"
        with self.assertRaises(ValueError):
            self.pair()
