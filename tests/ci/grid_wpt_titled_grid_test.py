"""Fixed captions are paired; all tested and reference content still reaches native paint."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade_fonts, glyph_paint, protocol, titled_grid


class TitledGridTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="p", parent=-1, line=1, text="Compare the rectangles."),
                      dict(tag="div", parent=-1, line=2, text="", offsets=[0, 0]),
                      dict(tag="div", parent=1, line=3, text="\xa0"),
                      dict(tag="div", parent=1, line=4, text="\xa0")]
        heading = {"height": "48px", "margin-left": "3px", "margin-top": "6px",
                   "margin-bottom": "8px", "margin-right": "4px"}
        self.test = [heading, {"display": "grid", "width": "175px", "grid-template-columns": "2fr 3fr"},
                     {"grid-column-start": "1", "background-color": "rgb(10, 20, 30)"},
                     {"grid-column-start": "2", "background-color": "rgb(45, 60, 90)"}]
        self.ref = deepcopy(self.nodes)
        self.styles = [dict(heading), {"width": "175px"},
                       {"float": "left", "width": "70px", "background-color": "rgb(10, 20, 30)"},
                       {"float": "left", "width": "105px", "background-color": "rgb(45, 60, 90)"}]

    def pair(self):
        return titled_grid.pair(self.nodes, self.test, self.ref, self.styles, "ref", True)

    def test_nbsp_measured_natively_and_float_offsets_independent(self):
        self.assertTrue(titled_grid.matches(self.nodes, self.test))
        data = self.pair()
        self.assertIn("grid-template-columns:2fr 3fr", data["declarations"])
        self.assertEqual(data["reference_case"]["children"][1]["margin_left"], 70)
        for tree in (data, data["reference_case"]):
            for child in tree["children"]:
                self.assertEqual((child["text_char_0"], child["text_em"]), (160, 16))
                self.assertFalse(child.keys() & {"max_content", "line_height", "height"})
        self.styles[2]["width"] = "62px"
        changed = self.pair()
        self.assertEqual(protocol.request(0, data), protocol.request(0, changed))
        self.assertEqual(changed["reference_case"]["children"][1]["margin_left"], 62)
        self.styles[3]["clear"] = "both"
        clear = self.pair()["reference_case"]["children"][1]
        self.assertIn("grid-row-start:2", clear["declarations"])
        self.assertEqual(clear.get("margin_left", 0), 0)

    def test_z_order_keeps_even_occluded_native_glyph_runs(self):
        self.nodes[2]["text"] = "under"
        self.nodes[3]["text"] = self.ref[2]["text"] = "over"
        self.test[2].update({"grid-column-end": "span 2", "z-index": "9"})
        self.test[3].update({"grid-column-start": "1", "z-index": "10"})
        case = self.pair()
        self.assertEqual(glyph_paint._words(case), {b"under": 1, b"over": 1})
        self.assertEqual(glyph_paint._words(case["reference_case"]), {b"over": 1})
        self.assertEqual([child["z"] for child in case["children"]], [9, 10])

    def test_nbsp_and_visible_text_use_the_same_document_font(self):
        self.ref[2]["text"] = "up"
        self.ref[3]["text"] = " \n\xa0\t"
        self.ref[1]["text"] = "\t \n"
        cascade_fonts.attach([dict(nodes=self.ref, check_wrapper=True)], ["Example Sans", [self.styles]])
        self.assertNotIn("default_family", self.ref[1])
        visible, space = self.pair()["reference_case"]["children"]
        self.assertEqual(visible["default_family"], "Example Sans")
        self.assertEqual(space["default_family"], visible["default_family"])
        self.assertEqual(space["text_char_0"], 160)
        self.assertFalse({"line_height", "max_content", "paint_label"} & space.keys())

    def test_nested_block_keeps_its_own_size_and_line(self):
        self.nodes[2].update(text="", offsets=[0])
        self.nodes.insert(3, dict(tag="div", parent=2, line=3, text="\xa0"))
        self.test.insert(3, {"width": "68px"})
        child, = self.pair()["children"][0]["children"]
        self.assertEqual((child["width"], child["text_char_0"]), (68, 160))
        self.test[3]["float"] = "left"
        with self.assertRaises(ValueError):
            self.pair()

    def test_refuse_different_headings_painted_titles_and_unmodeled_boxes(self):
        for sheet, i, extra in ((self.styles, 0, {"height": "51px"}),
                                (self.test, 2, {"font-family": "Ahem"}),
                                (self.test, 1, {"position": "absolute"}),
                                (self.styles, 3, {"width": "108px"}),
                                (self.styles, 2, {"float": "right"})):
            kept, sheet[i] = sheet[i], sheet[i] | extra
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                self.pair()
            sheet[i] = kept
        self.ref[0]["text"] += " Changed"
        with self.assertRaisesRegex(ValueError, "different"):
            self.pair()
        self.ref[0]["text"] = self.nodes[0]["text"]
        for extra in ({"background-color": "rgb(3, 4, 5)"}, {"::after": {}}, {"margin-top": "-1px"}):
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                titled_grid.pair(self.nodes, [self.test[0] | extra, *self.test[1:]], self.ref,
                                 [self.styles[0] | extra, *self.styles[1:]], "ref", True)

    def test_ownership(self):
        self.assertLessEqual(len(Path(titled_grid.__file__).read_text().splitlines()), 160)


if __name__ == "__main__":
    unittest.main()
