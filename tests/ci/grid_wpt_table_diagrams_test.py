"""The table host supplies only intrinsic sizes, never the expected painted size."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import diagram, measurements, protocol


def node(parent, tag="div", **extra):
    return dict(parent=parent, tag=tag, text="", line=1, **extra)


class SingleCellTableTest(unittest.TestCase):
    def test_empty_table_ratio_and_height_are_resolved_by_grid(self):
        nodes = [node(-1, attrs={}), node(0, attrs={"data-expected-width": "99"})]
        parent = {"display": "inline-grid", "width": "31px", "height": "47px"}
        child = {"display": "table", "height": "100%", "aspect-ratio": "3 / 4",
                 "box-sizing": "border-box", "justify-self": "start", "selected": True}
        row, = measurements.Layout(nodes, [parent, child]).cases()
        box, = protocol.flatten(row["children"])
        self.assertTrue(box["fixed_table"])
        self.assertEqual((box["child_count"], box["height_percent"]), (0, 100))
        self.assertIn("aspect-ratio:3 / 4", box["declarations"])
        self.assertIn("justify-self:start", box["declarations"])
        self.assertNotIn("width", box)
        for change in ({"width": "1px"}, {"padding-left": "2px"}, {"height": "auto"}):
            bad, = measurements.Layout(nodes, [parent, child | change]).cases()
            self.assertEqual(bad["kind"], "unsupported")
        nodes[1]["text"] = "not empty"
        bad, = measurements.Layout(nodes, [parent, child]).cases()
        self.assertEqual(bad["kind"], "unsupported")

    def test_anonymous_table_item_passes_the_child_box_not_the_final_size(self):
        tree = [node(-1), node(0), node(1)]
        styles = [{"display": "grid", "grid-template-columns": "45% 55%", "width": "300px"},
                  {"display": "table", "background-color": "rgb(0, 128, 0)"},
                  {"width": "13px", "height": "73px"}]
        request = diagram.request(tree, styles, 0)
        self.assertIn("45% 55%", request["declarations"])
        root, inner = protocol.flatten(request["children"])
        self.assertTrue(root["fixed_table"])
        self.assertNotIn("width", root)
        self.assertNotIn("height", root)
        self.assertEqual((root["child_count"], inner["width"], inner["height"]), (1, 13, 73))
        for change in ({"width": "40%"}, {"display": "inline-block"}, {"padding-top": "1px"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                diagram.request(tree, [*styles[:2], {**styles[2], **change}], 0)
        with self.assertRaises(ValueError):
            diagram.request(tree+[node(1)], styles+[styles[2]], 0)

    def test_transparent_cell_only_wraps_a_fixed_track_and_replaced_item(self):
        tree = [node(-1), node(0),
                node(1, "img", image=dict(image_width=201, image_height=203,
                                          image_r=0, image_g=128, image_b=0))]
        styles = [{"display": "table-cell"},
                  {"display": "grid", "grid-template-columns": "111px", "grid-template-rows": "99px"},
                  {"height": "100%"}]
        row = diagram.request(tree, styles, 0)
        self.assertEqual(row["context"], {"table_cell": True})
        self.assertIn("grid-template-rows:99px", row["declarations"])
        self.assertEqual(row["children"][0]["height_percent"], 100)
        self.assertNotIn("height", row["children"][0])
        for target, changes in ((0, {"padding-top": "3px"}), (1, {"grid-template-columns": "auto"}),
                                (2, {"height": "auto"})):
            changed = list(styles)
            changed[target] = {**changed[target], **changes}
            with self.subTest(target=target), self.assertRaises(ValueError):
                diagram.request(tree, changed, 0)


if __name__ == "__main__":
    unittest.main()
