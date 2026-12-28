"""Baseline export must affect surrounding text, table cells and clipped glyphs."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import alignment_container as container
from grid_wpt_support import cascade, corpus, glyph_paint, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


class ContainerBaselines(unittest.TestCase):
    def test_no_missing_words_or_blank_controls(self):
        text = container._scroll("first word\0second\0third")
        self.assertEqual((text["break_one"], text["break_two"], text["visible_words"]), (2, 3, 4))
        for invalid in ("one\0two", "one\0\0three", "unsupported!\0two\0three"):
            with self.assertRaises(ValueError):
                container._scroll(invalid)
        ref = dict(kind="reftest", property="alignment-container", declarations="display:inline-flex", children=[text])
        row = ref | dict(declarations="display:inline-grid", reference_case=ref)
        trace = "80 60 : 0 0 80 60 0 0 0"
        result = reftest.compare(row, trace, [("ok", trace)])
        self.assertEqual(result["status"], "failed")
        self.assertIn("missing native glyph", result["error"])
        self.assertEqual(reftest.compare(row, "80 59 : 0 0 80 59 0 0 0", [("ok", trace)])["error"],
                         "different baseline advances")

    @unittest.skipUnless((GRID/container.NAME).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_actual_line_and_table_inputs(self):
        files = inventory.inventory(GRID, [container.NAME, container.REF])
        rows = reftest.collect(GRID, files, [container.NAME], cascade.browser_path())[container.NAME]
        self.assertEqual(len(rows), 15)
        for index, row in enumerate(rows):
            ref = row["reference_case"]
            self.assertIn("grid", row["declarations"])
            self.assertIn("flex", ref["declarations"])
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, ref))
            self.assertEqual(glyph_paint._words(row), glyph_paint._words(ref))
            self.assertEqual(row["context"]["available_width"], 800 if index < 9 else 360)
        self.assertIn("writing-mode:vertical-rl", rows[1]["children"][-2]["declarations"])
        self.assertTrue(rows[2]["children"][-2]["label_bold"])
        self.assertEqual(rows[5]["context"]["outer_bottom"], 20)
        self.assertEqual(len(rows[5]["children"]), 2)  # empty grid, both exterior text runs
        self.assertTrue(rows[9]["children"][-2]["absolute"])
        self.assertIn("margin-top:auto", rows[10]["children"][-1]["declarations"])
        self.assertEqual(rows[11]["context"]["siblings"], 3)
        self.assertTrue(rows[12]["context"]["last_line"])
        self.assertEqual(rows[13]["context"]["row_height"], 50)
        self.assertTrue(rows[13]["children"][0]["cell_bottom"])
        self.assertTrue(rows[13]["children"][2]["cell_top"])
        scroller = rows[14]["context"]
        self.assertNotIn("width", scroller)
        self.assertEqual((scroller["initial_width"], scroller["scroll_top"]), (150, 999))
        self.assertEqual(glyph_paint._words(rows[14])[b"won't"], 1)


if __name__ == "__main__":
    unittest.main()
