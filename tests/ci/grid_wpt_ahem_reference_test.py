"""Independent Ahem markers, line breaks and wrap requests for reftests."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import ahem_reference, backdrop, diagram, reference, reftest

FONT = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px"}


def node(parent, text="", tag="div"):
    return dict(parent=parent, text=text, tag=tag, line=parent+10)


class AhemTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [node(-1), node(0, "XX\0X X"), node(1, tag="br"), node(-1), node(3, "XX X")]
        self.styles = [{**FONT, "position": "absolute", "width": "60px", "height": "50px",
                        "z-index": "-1", "background-color": "rgb(0, 128, 0)"},
                       {**FONT, "position": "absolute", "left": "5px", "top": "8px",
                        "color": "rgb(255, 0, 0)"}, {**FONT, "display": "inline"},
                       {"display": "grid", "width": "60px"},
                       {**FONT, "color": "rgb(0, 128, 0)", "writing-mode": "vertical-lr"}]

    def test_markers_never_feed_wrap_decisions(self):
        nodes, styles, root, paint = backdrop.peel(self.nodes, self.styles, 0)
        self.assertEqual(paint, [[0, 0, 60, 50, 0, 128, 0], [5, 8, 20, 10, 255, 0, 0],
                                 [5, 18, 10, 10, 255, 0, 0], [25, 18, 10, 10, 255, 0, 0]])
        req = diagram.request(nodes, styles, root)
        box, = req["children"]
        self.assertTrue(box["vertical"])
        self.assertEqual((box["word_0"], box["word_1"], box["space_width"]), (20, 10, 10))
        self.assertEqual(box["glyph_g"], 128)
        self.assertNotIn("top", box)
        self.assertNotIn("width", box)
        self.assertNotIn("height", box)
        self.styles[1]["left"] = "8px"
        nodes, styles, root, shifted = backdrop.peel(self.nodes, self.styles, 0)
        self.assertNotEqual(shifted, paint)
        self.assertEqual(diagram.request(nodes, styles, root), req)

    def test_unambiguous_reference_runs(self):
        for width in (None, 39):
            with self.assertRaises(ValueError):
                ahem_reference.runs("XX X", FONT, 0, 0, width)
        layers = reference.rectangles([node(-1, "xx")],
                                      [{**FONT, "width": "25px", "padding-left": "3px"}])
        self.assertEqual(layers, [[3, 0, 20, 10, 0, 0, 0]])
        for change in ({"display": "none"}, {"background-color": "rgb(1, 2, 3)"}):
            self.setUp()
            self.styles[2].update(change)
            with self.assertRaises(ValueError):
                backdrop.peel(self.nodes, self.styles, 0)

    def test_break_all_changes_only_break_opportunities(self):
        styles = [self.styles[3], {**FONT, "word-break": "break-all"}]
        box, = diagram.request([node(-1), node(0, "XXXX")], styles, 0)["children"]
        self.assertTrue(box["break_all"])
        self.assertEqual((box["min_content"], box["max_content"]), (10, 40))
        self.assertEqual([box[f"word_{i}"] for i in range(4)], [10]*4)
        with self.assertRaises(ValueError):
            diagram.request([node(-1), node(0, "XX X")], styles, 0)

    def test_ownership(self):
        self.assertLessEqual(len(Path(ahem_reference.__file__).read_text().splitlines()), 100)
        header = (ROOT / "tests/ui/grid_wpt_words.hpp").read_text()
        self.assertLessEqual(len(header.splitlines()), 55)
        self.assertNotIn("reference", header)

    def test_native_solid_text_coverage_on_both_sides(self):
        case = diagram.request([node(-1), node(0, "XX")], [self.styles[3], FONT], 0)
        case["reference_case"] = diagram.request([node(-1), node(0, "XX")],
                                                  [{"display": "grid", "width": "50px"}, FONT], 0)
        ref = [("ok", "0 3.3 20 10 1 2 3")]
        exact = reftest.compare(case, "0 3.4 20 10 1 2 3", ref)
        self.assertEqual(exact["coverage"], exact["reference_coverage"])
        self.assertNotEqual(exact["actual"], exact["expected_rectangles"])
        self.assertEqual(reftest.compare(case, "0 3.6 20 10 1 2 3", ref)["status"], "failed")
        self.assertEqual(reftest.compare(case, "0 3.5 20 10 1 2 3", ref)["status"], "unsupported")


if __name__ == "__main__":
    unittest.main()
