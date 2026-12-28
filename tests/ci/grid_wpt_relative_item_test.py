"""Matching Grid item positioning trees must preserve occluded descendants."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, diagram, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


def node(parent=-1, tag="div"):
    return dict(tag=tag, parent=parent, line=1, attrs={}, text="")


class RelativeItemTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [node(), node(0), node(1), node(2, "span"), node(3), node(0)]
        self.grid = {"display": "grid", "grid-template-columns": "40px 60px", "grid-template-rows": "30px"}
        self.host = {"position": "relative", "grid-column-start": "2"}
        self.leaf = {"position": "absolute", "background-color": "rgb(255, 0, 0)",
                     "width": "50%", "height": "100%"}
        self.sibling = {"position": "absolute", "background-color": "rgb(0, 128, 0)",
                        "width": "83px", "height": "32px"}
        self.styles = [self.grid, self.host, {}, {"display": "inline"}, self.leaf, self.sibling]

    def request(self):
        return diagram.request(self.nodes, self.styles, 0)

    def test_percentage_sizes_remain_unresolved_through_two_wrappers(self):
        row = self.request()
        host, outer, inner, leaf, sibling = protocol.flatten(row["children"])
        self.assertTrue(host["item_position_host"] and host["stack_level_zero"])
        self.assertEqual(host["declarations"], "grid-column-start:2")
        self.assertNotIn("width", host)
        self.assertEqual([b["child_count"] for b in (host, outer, inner)], [1, 1, 1])
        self.assertFalse(outer["inline_wrapper"])
        self.assertTrue(inner["inline_wrapper"])
        self.assertTrue(leaf["absolute"])
        self.assertNotIn("viewport_cb", leaf)
        self.assertEqual((leaf["width_percent"], leaf["height_percent"], leaf["fill_r"]), (50, 100, 255))
        self.assertTrue(sibling["viewport_cb"])
        self.assertEqual((sibling["width"], sibling["height"], sibling["fill_g"]), (83, 32, 128))
        self.leaf.update(position="fixed", width="150%")
        fixed = list(protocol.flatten(self.request()["children"]))[3]
        self.assertTrue(fixed["fixed"] and fixed["viewport_cb"])
        self.assertNotIn("absolute", fixed)
        self.assertEqual(fixed["width_percent"], 150)

    def test_expected_pixels_are_not_native_input(self):
        row = self.request()
        encoded = protocol.request(0, row)
        row["expected_rectangles"] = [[0, 0, 100, 100, 0, 128, 0]]
        self.assertEqual(encoded, protocol.request(0, row))
        self.leaf["background-color"] = "rgb(9, 5, 3)"
        self.assertNotEqual(encoded, protocol.request(0, self.request()))
        red, green = "0 0 100 100 255 0 0", "0 0 100 100 0 128 0"
        self.assertEqual(reftest.compare(row, red + " " + green)["status"], "passed")
        for output in (green + " " + red, "1 0 100 100 255 0 0 " + green, red):
            failed = reftest.compare(row, output)
            self.assertEqual(failed["status"], "failed")
            self.assertGreater(failed["differing_pixels"], 0)

    def test_unsupported_content_does_not_disappear(self):
        for i, change in ((0, {"direction": "rtl"}), (1, {"writing-mode": "vertical-rl"}),
                          (1, {"padding-left": "5px"}), (2, {"background-color": "rgb(9, 9, 9)"}),
                          (3, {"::before": {}}), (4, {"position": "fixed", "top": "1px"}),
                          (4, {"opacity": "0.3"}), (5, {"right": "0px"})):
            altered = self.styles.copy()
            altered[i] = altered[i] | change
            with self.subTest(i=i, change=change), self.assertRaises(ValueError):
                diagram.request(self.nodes, altered, 0)
        for i in range(1, 5):
            altered = self.nodes.copy()
            altered[i] = altered[i] | dict(text="x")
            with self.subTest(i=i), self.assertRaises(ValueError):
                diagram.request(altered, self.styles, 0)
        with self.assertRaises(ValueError):
            diagram.request([node(), node(0), node(1), node(1)],
                            [self.grid, self.host, self.leaf, {}], 0)
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "example.html"
            source.write_text('<link rel="stylesheet" href="support/other.css">', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "unsupported external stylesheet"):
                reftest.source(source, Path(tmp))

    def test_plain_in_flow_block_remains_in_flow(self):
        row = diagram.request([node(), node(0), node(1)],
                              [self.grid, self.host, {"width": "10px", "height": "15px"}], 0)
        item, = row["children"]
        self.assertNotIn("item_position_host", item)
        self.assertEqual((item["max_content"], item["line_height"]), (10, 15))

    @unittest.skipUnless(GRID.is_dir() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_pinned_sources_preserve_both_paint_layers(self):
        names = [f"grid-items/grid-items-relative-positioned-containing-block-{i:03}.html"
                 for i in range(1, 7)]
        files = inventory.inventory(GRID, names)
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        for i, name in enumerate(names, 1):
            with self.subTest(name=name):
                row, = results[name]
                self.assertEqual(row["kind"], "reftest", row)
                self.assertEqual(row["reference"], "../reference/ref-filled-green-100px-square.xht")
                boxes = list(protocol.flatten(row["children"]))
                self.assertEqual(sum(bool(b.get("static_wrapper")) for b in boxes), 2 if i in (2, 5) else 0)
                host, = [b for b in boxes if b.get("stack_level_zero")]
                self.assertEqual(host["child_count"], 2 if i == 6 else 1)
                self.assertEqual(boxes[0].get("absolute", False), i == 3)
                self.assertEqual(sum(bool(b.get("fixed")) for b in boxes), int(i >= 4))
                inks = [(b["fill_r"], b["fill_g"]) for b in boxes if "fill_r" in b]
                self.assertEqual(inks, [(255, 0)] * (2 if i == 6 else 1) + [(0, 128)])


if __name__ == "__main__":
    unittest.main()
