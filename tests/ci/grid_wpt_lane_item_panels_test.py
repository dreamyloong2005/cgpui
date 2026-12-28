"""Check lane item gallery independence and opaque image measurements."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_item_images, lanes_item_panels, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
GROUP = "grid-lanes/items"


def div(parent):
    return dict(parent=parent, tag="div", attrs={}, text="", line=1)


class LaneItemPanels(unittest.TestCase):
    def test_fixed_blocks_use_source_measurements(self):
        tree = [div(-1), div(0), div(1)]
        source = [{"display": "grid-lanes", "grid-template-columns": "1fr 30px", "width": "min-content"},
                  {"grid-column-start": "1", "grid-column-end": "span 2"},
                  {"width": "300px", "height": "50px", "selected": True, "background-color": "rgb(0, 255, 255)"}]

        def build(width):
            target = [{"width": width, "height": "50px", "background-color": "rgb(0, 255, 255)"}]
            return lanes_item_panels._square(tree, source, [div(-1)], target, "ref")
        a, b = build("300px"), build("301px")
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        self.assertNotEqual(a["expected_rectangles"], b["expected_rectangles"])
        self.assertEqual(a["children"][0]["max_content"], 300)
        self.assertIn("inline-size:min-content", a["declarations"])
        tree.append(div(2))
        source.append(source[-1])
        with self.assertRaisesRegex(ValueError, "nesting"):
            build("300px")

    def test_natural_size_and_ratio_must_reach_native_host(self):
        image = dict(image_width=31, image_height=44, image_r=1, image_g=57, image_b=0)
        tree = [div(-1), dict(div(0), tag="img", image=image), div(0)]
        css = [{"display": "inline-grid-lanes", "grid-template-rows": "minmax(auto, 0px)", "height": "200px"},
               {"overflow-x": "clip", "overflow-y": "clip"},
               {"aspect-ratio": "1 / 1", "background-color": "rgb(255, 0, 0)", "selected": True}]
        row = lanes_item_images._frame(tree, css, True)
        self.assertTrue(row["context"]["lane_minmax_image"])
        self.assertEqual(row["children"][0]["image_height"], 44)
        self.assertNotIn("height", row["children"][0])
        self.assertIn("aspect-ratio:1 / 1", row["children"][1]["declarations"])
        for key in ("image_width", "image_g"):
            tree[1]["image"] = {k: v for k, v in image.items() if k != key}
            with self.assertRaisesRegex(ValueError, "image frame"):
                lanes_item_images._frame(tree, css, True)

    @unittest.skipUnless((GRID/GROUP).is_dir() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_items_use_separate_native_diagrams(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/GROUP).rglob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if files[n]["type"] == "reftest" and lanes_item_panels.PATH.fullmatch(n)]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 14)
        self.assertEqual(sum(map(len, checks.values())), 174)
        for name, rows in checks.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["context"]["grid_profile"], 1)
                if target := row.get("reference_case"):
                    self.assertNotIn("grid_profile", target["context"])
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
                    self.assertEqual(reftest.compare(row, "", [])["status"], "failed")
                else:
                    self.assertTrue(row["expected_rectangles"])
        percentages = checks[GROUP+"/row-item-percentage-sizes-002.html"]
        self.assertEqual(len(percentages), 49)
        self.assertTrue(percentages[8]["reference_case"]["children"][0]["vertical"])
        self.assertIn("min-height:100%", percentages[8]["children"][0]["declarations"])
        self.assertTrue(all(c["intrinsic_gallery"] for c in checks[GROUP+"/column-intrinsic-maximums.html"]))


if __name__ == "__main__":
    unittest.main()
