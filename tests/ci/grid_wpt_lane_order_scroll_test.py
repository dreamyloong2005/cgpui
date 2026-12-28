"""Verify lane order and independent nested scrollbar references."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_order, lanes_nested_scroll, lanes_visual_paint, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class LaneOrderScroll(unittest.TestCase):
    def test_order_requires_all_digits_and_decorations(self):
        row = dict(order_labels=True, children=[])
        with self.assertRaises(ValueError):
            lanes_visual_paint._atoms(row, "0 0 2 2 1 2 3 " * 34)

    def test_nested_scroll_rejects_bad_traces(self):
        row = dict(context=dict(scrollbar_height=16), children=[])
        paint = "0 0 1 1 0 0 0 " * 17 + "0 0 1 1 0 128 0 0 0 1 1 0 0 255"
        metrics = "16 2 4 5 6 7 6"
        lanes_nested_scroll._trace(row, metrics + " : " + paint)
        for s in ("0 2 4 5 6 7 6", "16 2 4 5 6 5 6", "16 2 4 5 6 7 7", "16 nan 4 5 6 7 6"):
            with self.assertRaises(ValueError):
                lanes_nested_scroll._trace(row, s + " : " + paint)
        with self.assertRaises(ValueError):
            lanes_nested_scroll._trace(row, metrics + " : " + paint.split(" ", 7)[-1])

    @unittest.skipUnless((GRID/lanes_order.NAME).is_file() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_layout_inputs(self):
        names = [lanes_order.NAME, lanes_nested_scroll.NAME]
        files = inventory.inventory(GRID, [*lanes_order.PINS, *lanes_nested_scroll.PINS])
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        order, = results[names[0]]
        self.assertEqual([b["text_char_0"] for b in order["children"]], list(b"123456"))
        self.assertIn("order:1", order["children"][4]["declarations"])
        self.assertIn("span 2", order["children"][4]["declarations"])
        self.assertNotIn("-lanes", order["reference_case"]["declarations"])
        scroll, = results[names[1]]
        for forced, row in enumerate((scroll, scroll["reference_case"])):
            self.assertEqual(row["context"]["forced_scroll"], bool(forced))
            self.assertEqual(row["context"]["scrollbar_height"], 16)
            child = row["children"][0]
            self.assertEqual("-lanes" in child["template"], not forced)
            self.assertEqual("width" in child, bool(forced))
            middle = child["children"][0]
            self.assertEqual(middle["padding_bottom"], 0)
            self.assertTrue(middle["scrollable_x"])


if __name__ == "__main__":
    unittest.main()
