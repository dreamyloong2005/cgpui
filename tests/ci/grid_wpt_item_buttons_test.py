"""Buttons compare actual border boxes and ink; only the inline reference fixes two sizes."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, glyph_paint, inventory, item_buttons, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


class AlignmentButtons(unittest.TestCase):
    @unittest.skipUnless((GRID/item_buttons.NAME).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
    def test_pinned_grid_and_inline_boxes(self):
        name, ref = item_buttons.NAME, item_buttons.REF
        files = inventory.inventory(GRID, [name, ref])
        row, = reftest.collect(GRID, files, [name], cascade.browser_path())[name]
        self.assertEqual(row["property"], "item-buttons", row)
        target = row["reference_case"]
        self.assertNotIn("control_width", protocol.request(0, row))
        self.assertEqual(protocol.request(0, target).count("control_width"), 2)
        self.assertEqual([b["image_width"] for b in row["children"][3:]], [50, 50, 50])
        self.assertEqual([b["image_width"] for b in target["children"][3:]], [50, 200, 50])
        self.assertEqual(target["children"][3]["margin_right"], 150)
        for b, align in zip(row["children"], ["normal", "stretch", "start"]*2, strict=True):
            self.assertEqual(set(b["declarations"].split(";")), {"align-self:"+align, "justify-self:"+align})
        self.assertEqual(glyph_paint._words(row), glyph_paint._words(target))
        self.assertEqual(row["children"][0]["fill_r"], target["children"][0]["fill_r"])

    def test_compares_chrome_bounds_and_ink_independently(self):
        row = dict(kind="reftest", property="item-buttons", children=[glyph_paint.label("X", {})])
        row["reference_case"] = dict(row, declarations="display:grid")
        data = "0 0 34 20 34 0 34 20 68 0 11 10 | G 58 1 1 2 2 1 255 0 0 80ff"
        expected = [("ok", data)]
        self.assertEqual(reftest.compare(row, data, expected)["status"], "passed")
        for changed in (data.replace("68", "69"), data.replace("ff", "fe"), data.replace("34", "nan"),
                        data.split("|")[0], data.split("|")[1]):
            self.assertEqual(reftest.compare(row, changed, expected)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
