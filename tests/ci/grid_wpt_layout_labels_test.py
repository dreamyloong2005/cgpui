"""checkLayout labels are layout inputs; never use authored geometry as text metrics."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_labels, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class LayoutLabelsTest(unittest.TestCase):
    def test_anonymous_item_reserves_an_unaddressable_native_slot(self):
        node = dict(tag="div", attrs={"data-expected-width": "80"}, text="12")
        style = {"font-family": "Ahem", "font-size": "15px", "line-height": "15px",
                 "grid-template-columns": "subgrid", "grid-row-start": "2"}
        indices = [0, 1]
        child, = layout_labels.anonymous(node, style, [], indices)
        self.assertEqual(child["max_content"], 30)
        self.assertNotIn("declarations", child)
        self.assertEqual(indices, [0, 1, None])
        with self.assertRaises(ValueError):
            layout_labels.anonymous(node, style, [2], indices)

    def test_hard_vertical_lines_preserve_characters_not_anticipated_offsets(self):
        node = dict(tag="div", attrs={"data-offset-x": "60"}, text="line1\0line2")
        style = {"writing-mode": "vertical-rl", "font-size": "20px", "line-height": "17px"}
        box = layout_labels.leaf(node, style, {}, False)
        self.assertTrue(box["vertical_rl"])
        self.assertEqual((box["text_em"], box["line_height"]), (20, 17))
        self.assertEqual(box["text_char_5"], 0)
        self.assertNotIn("max_content", box)
        node["attrs"]["data-offset-x"] = "300"
        self.assertEqual(layout_labels.leaf(node, style, {}, False), box)
        for changed in (dict(node, text="line1"), dict(node, text="line one\0line two")):
            with self.assertRaises(ValueError):
                layout_labels.leaf(changed, style, {}, False)

    @unittest.skipUnless(GRID.exists() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_pinned_geometry_programs(self):
        names = [f"subgrid/subgrid-baseline-{n:03}.html" for n in (10, 11, 13, 14, 15)]
        names.append("subgrid/align-self-baseline-with-subgrid-mbp.html")
        names.extend(f"alignment/grid-{mode}-baseline-{n:03}.html" for mode, n in
                     (("align", 1), ("align", 2), ("justify", 2), ("justify", 5)))
        names.extend(f"grid-definition/grid-auto-repeat-min-size-{n:03}.html" for n in (3, 4))
        names.append("placement/grid-implicit-columns-for-items-locked-to-row-001.html")
        groups = geometry.collect(GRID, names, cascade.browser_path())
        rows = [c for n in names for c in groups[n]]
        self.assertEqual({r["kind"] for r in rows}, {"geometry"})
        self.assertEqual((len(rows), sum(len(r["checks"]) for r in rows)), (20, 241))
        for row in rows:
            self.assertEqual(protocol.request(0, row), protocol.request(0, dict(row, checks=[])))
            boxes = list(protocol.flatten(row["children"]))
            self.assertTrue(all(check["index"] <= len(boxes) for check in row["checks"]))


if __name__ == "__main__":
    unittest.main()
