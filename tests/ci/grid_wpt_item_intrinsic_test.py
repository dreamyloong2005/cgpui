"""Dependencies with indefinite percentages must survive until native layout."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
TABLE = "table-with-infinite-max-intrinsic-width.html"
FLEX = "grid-items/grid-item-overflow-auto-max-height-percentage.html"


class IntrinsicItems(unittest.TestCase):
    @unittest.skipUnless((GRID/FLEX).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
    def test_pinned_nested_flex_keeps_three_authored_differences(self):
        files = inventory.inventory(GRID, [FLEX, FLEX.replace(".html", "-ref.html")])
        row, = reftest.collect(GRID, files, [FLEX], cascade.browser_path())[FLEX]
        self.assertEqual(row["property"], "item-flex", row)
        target = row["reference_case"]
        self.assertEqual(row["context"]["height"], 200)
        self.assertNotIn("height", target["context"])
        self.assertEqual(row["children"][0]["height_percent"], 100)
        self.assertNotIn("height_percent", target["children"][0])
        for sample in (row, target):
            sidebar, control, grid, empty, port, block = sample["children"]
            self.assertIn("grid-template-rows:50px 1fr", grid["template"])
            self.assertEqual("max-height:100%" in port["declarations"], sample is row)
            self.assertTrue(port["scrollable_y"])
            self.assertEqual(block["height"], 400)
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))

    @unittest.skipUnless((GRID/FLEX).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
    def test_both_table_paths_preserve_cell_contents_and_fraction(self):
        names = ["grid-items/"+prefix+TABLE for prefix in ("", "item-with-")]
        rows = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        for index, name in enumerate(names):
            row, = rows[name]
            self.assertEqual(row["property"], "item-table", row)
            self.assertIn("grid-template-columns:max-content", row["declarations"])
            table, first, second = row["children"]
            self.assertEqual((table["wrapped"], table["height"]), (bool(index), 50))
            self.assertEqual([first["text_char_0"], second["text_char_0"]], [160, 160])
            self.assertEqual(first["width_percent"], 100)
            self.assertNotIn("width_percent", second)
            self.assertNotIn("max_content", protocol.request(0, row))
            self.assertNotIn("width", table)
            self.assertEqual(protocol.request(0, row), protocol.request(0, dict(row, expected_rectangles=[])))


if __name__ == "__main__":
    unittest.main()
