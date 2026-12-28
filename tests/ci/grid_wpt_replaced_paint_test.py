"""Opaque lane images with CSS caps; transparent images still participate in Grid."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, replaced_paint, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


def nodes():
    return [dict(line=1, tag="div", parent=-1, text="", attrs={}),
            dict(line=2, tag="img", parent=0, text="", attrs={},
                 image=dict(image_width=170, image_height=200, image_r=255, image_g=0, image_b=0))]


class ReplacedPaintTest(unittest.TestCase):
    def setUp(self):
        self.root = {"selected": True, "display": "grid-lanes", "grid-template-rows": "repeat(auto-fill, auto)",
                     "height": "425px", "row-gap": "10px", "column-gap": "8px", "fit-tolerance": "0px"}
        self.image = replaced_paint._CLIP | {"height": "stretch", "max-height": "50px", "aspect-ratio": "auto 170 / 200"}

    def test_stretch_cap_and_ratio_reach_native_grid(self):
        a = replaced_paint.request(nodes(), [self.root, self.image], 0, False, True)
        self.assertTrue(a["context"]["lane_images"] and a["context"]["lane_rows"])
        self.assertIn("row-gap:10px", a["declarations"])
        child, = a["children"]
        self.assertEqual((child["max_height"], child["image_height"]), (50, 200))
        self.assertIn("height:stretch", child["declarations"])
        self.assertIn("max-height:50px", child["declarations"])
        b = replaced_paint.request(nodes(), [self.root, self.image | {"aspect-ratio": "1 / 1"}], 0, False, True)
        self.assertNotEqual(protocol.request(0, a), protocol.request(0, b))

    def test_unsupported_lane_images_rejected(self):
        for style in ({"padding": "1px"}, {"max-height": "10%"}, {"::after": {}}, {"opacity": "0.75"},
                      {"width": "20px"}, {"overflow-x": "hidden"}, {"aspect-ratio": "0 / 0"}):
            with self.subTest(style=style), self.assertRaises(ValueError):
                replaced_paint.request(nodes(), [self.root, self.image | style], 0, False, True)
        tree = nodes()
        tree[-1]["image"]["texels"] = []
        with self.assertRaises(ValueError):
            replaced_paint.request(tree, [self.root, self.image], 0, False, True)

    def test_only_fully_transparent_image_without_other_paint(self):
        frame = {"selected": True, "display": "inline-grid", "grid-template-rows": "80px",
                 "background-color": "rgb(0, 128, 0)"}
        leaf = replaced_paint._CLIP | {"align-self": "stretch", "opacity": "0"}
        row = replaced_paint.request(nodes(), [frame, leaf], 0, False, False)
        self.assertEqual(row["property"], "image-alpha")
        self.assertEqual(row["children"][0]["opacity"], 0)
        self.assertEqual(row["children"][0]["image_r"], 255)
        row["expected_rectangles"] = [[0, 0, 68, 80, 0, 128, 0]]
        value = "0 0 68 80 0 128 0"
        self.assertEqual(reftest.compare(row, value)["status"], "passed")
        self.assertEqual(reftest.compare(row, value + " " + value)["status"], "failed")
        self.assertIsNone(replaced_paint.request(nodes(), [frame, leaf | {"opacity": "0.1"}], 0, False, False))
        with self.assertRaises(ValueError):
            replaced_paint.request(nodes(), [frame, leaf | {"outline-style": "solid"}], 0, False, False)

    @unittest.skipUnless((GRID / "grid-items").exists() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_verified_pngs_and_native_layout_references(self):
        prefix = "grid-lanes/track-sizing/auto-repeat/intrinsic-auto-repeat/"
        names = [prefix + n + "-auto-repeat-auto-" + p + ".html"
                 for n, p in (("column", "025"), ("row", "025"), ("row", "027"))]
        refs = [n.replace(".html", "-ref.html") for n in names]
        names.append("grid-items/aspect-ratio-004.html")
        rows = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        for n in names[:-1]:
            row, = rows[n]
            self.assertTrue(row["context"]["lane_images"])
            self.assertEqual(len(row["children"]), 6)
            self.assertTrue(row["reference_case"]["declarations"].startswith("display:grid;"))
        self.assertEqual(rows[names[-1]][0]["property"], "image-alpha")


if __name__ == "__main__":
    unittest.main()
