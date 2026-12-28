"""Native block metrics, painted leaves and out-of-flow descendant requests."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import block_content, diagram, protocol


class BlockContentTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", parent=i-1, line=i+10, text="") for i in range(3)]
        self.grid = {"display": "grid", "width": "100px", "height": "100px",
                     "grid-template-columns": "40px 60px"}
        self.host = {"grid-column-start": "2", "padding-left": "7px"}
        self.leaf = {"width": "80px", "height": "45px"}

    def request(self):
        result = diagram.request(self.nodes, [self.grid, self.host, self.leaf], 0)
        protocol.request(0, result)
        return result["children"][0]

    def test_fixed_ink_and_transparent_metrics(self):
        item = self.request()
        self.assertEqual((item["min_content"], item["max_content"], item["line_height"]),
                         (80, 80, 45))
        self.assertNotIn("block_r", item)
        self.leaf["background-color"] = "rgb(1, 2, 3)"
        item = self.request()
        self.assertEqual((item["block_r"], item["block_g"], item["block_b"]), (1, 2, 3))
        self.assertNotIn("glyph_r", item)
        self.assertEqual(item["padding_left"], 7)
        self.assertNotIn("left", item)

    def test_inline_baseline_is_not_suppressed(self):
        self.host["line-height"] = "0px"
        self.leaf["display"] = "inline-block"
        item = self.request()
        self.assertEqual((item["baseline_y"], item["last_baseline_y"]), (45, 45))
        self.leaf["background-color"] = "rgb(10, 20, 30)"
        with self.assertRaisesRegex(ValueError, "paint dimensions"):
            self.request()

    def test_native_static_position_and_containing_block(self):
        self.grid["position"] = "relative"
        self.leaf.update(position="absolute", width="50%")
        self.leaf.update({"grid-column-start": "1", "background-color": "rgb(1, 2, 3)"})
        host, leaf = protocol.flatten([self.request()])
        self.assertEqual(host["child_count"], 1)
        self.assertTrue(host["block_anchor"])
        self.assertNotIn("max_content", host)
        self.assertTrue(leaf["absolute"])
        self.assertNotIn("viewport_cb", leaf)
        self.assertNotIn("left", leaf)
        self.assertEqual(leaf["declarations"], "grid-column-start:1")
        self.assertEqual((leaf["width_percent"], leaf["fill_g"]), (50, 2))

    def test_unknown_layout_or_paint_cannot_disappear(self):
        for mutation in ({"background-image": "url(test.png)"}, {"height": "20%"},
                         {"transform": "scale(2)"}, {"position": "absolute"},
                         {"display": "none"}, {"::after": {}}, {"outline-style": "solid"},
                         {"visibility": "hidden"}, {"opacity": "0.5"}):
            self.setUp()
            self.leaf.update(mutation)
            with self.subTest(mutation=mutation), self.assertRaises(ValueError):
                self.request()
        for mutation in ({"text": "A"}, {"image": {}}, {"tag": "input"}):
            self.setUp()
            self.nodes[-1].update(mutation)
            with self.subTest(mutation=mutation), self.assertRaises(ValueError):
                self.request()

    def test_ownership(self):
        src = Path(block_content.__file__).read_text(encoding="utf8")
        self.assertLessEqual(len(src.splitlines()), 90)
        self.assertNotIn("reference.rectangles", src)


if __name__ == "__main__":
    unittest.main()
