"""Orthogonal Grid leaves preserve authored direction, positioning and text."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, diagram, glyph_paint, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class OrthogonalPaintTest(unittest.TestCase):
    def test_positioned_and_flow_labels_get_distinct_native_requests(self):
        nodes = [dict(parent=-1, tag="div", text="", line=1, attrs={}),
                 dict(parent=0, tag="div", text="First   item", line=2, attrs={})]
        parent = dict(display="grid", position="relative")
        style = {"writing-mode": "vertical-lr", "grid-column-start": "2", "height": "100%"}
        flow = diagram.request(nodes, [parent, style], 0)
        absolute = diagram.request(nodes, [parent, dict(style, position="absolute", right="5px")], 0)
        self.assertNotEqual(protocol.request(0, flow), protocol.request(0, absolute))
        for side in (flow, absolute):
            leaf, = side["children"]
            self.assertTrue(leaf["paint_label"] and leaf["vertical"])
            self.assertFalse(leaf["vertical_rl"])
            self.assertIn("writing-mode:vertical-lr", leaf["declarations"])
            self.assertIn("grid-column-start:2", leaf["declarations"])
            self.assertEqual(leaf["height_percent"], 100)
            self.assertNotIn("max_content", leaf)
            self.assertNotIn("line_height", leaf)
            self.assertEqual(bytes(leaf["text_char_" + str(i)] for i in range(10)), b"First item")
        self.assertNotIn("absolute", flow["children"][0])
        self.assertEqual(absolute["children"][0]["right"], 5)
        self.assertTrue(absolute["children"][0]["absolute"])

    def test_ahem_is_fixed_advance_not_a_platform_glyph(self):
        nodes = [dict(parent=-1, tag="div", text="", line=1, attrs={}),
                 dict(parent=0, tag="div", text="AA B", line=2, attrs={})]
        style = {"writing-mode": "vertical-rl", "font-family": "Ahem",
                 "font-size": "10px", "line-height": "10px"}
        row = diagram.request(nodes, [dict(display="grid"), style], 0)
        leaf, = row["children"]
        self.assertNotIn("paint_label", leaf)
        self.assertTrue(leaf["vertical_rl"])
        self.assertEqual((leaf["word_0"], leaf["word_1"], leaf["space_width"]), (20, 10, 10))
        self.assertIn("glyph_r", leaf)

    def test_no_fake_bidi_upright_or_external_anchor(self):
        node = dict(text="Word")
        style = {"writing-mode": "vertical-rl"}
        parent = dict(display="grid")
        self.assertTrue(glyph_paint.vertical_leaf(node, style, parent)["vertical_rl"])
        for extra in (dict(position="absolute"), dict(direction="rtl"),
                      {"text-orientation": "upright"}, {"font-family": "unknown"}):
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                glyph_paint.vertical_leaf(node, style | extra, parent)

    @unittest.skipUnless(GRID.is_dir() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_pinned_positioned_orthogonal_grid_pairs(self):
        paths = [f"abspos/orthogonal-positioned-grid-items-{i:03}.html" for i in range(1, 11)]
        files = inventory.inventory(GRID, [*paths, *[p.replace(".html", "-ref.html") for p in paths
                                                     if (GRID / p.replace(".html", "-ref.html")).is_file()]])
        rows = reftest.collect(GRID, files, paths, cascade.browser_path())
        for path, (row,) in rows.items():
            with self.subTest(path=path):
                self.assertEqual(row["kind"], "reftest", row)
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                for side in (row, row["reference_case"]):
                    self.assertEqual(len(side["children"]), 4)
                    self.assertTrue(all(b["vertical"] and b["paint_label"] for b in side["children"]))


if __name__ == "__main__":
    unittest.main()
