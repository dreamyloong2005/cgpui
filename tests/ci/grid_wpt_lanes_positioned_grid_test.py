"""Preserve the clip and original physical sizes during inherited lane measurement."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import lanes_frames


class PositionedLaneTest(unittest.TestCase):
    def setUp(self):
        self.ns = [dict(tag="div", parent=p, line=i+1, text="", attrs={})
                   for i, p in enumerate((-1, 0, 1, 1, 3))]
        green = {"background-color": "rgb(0, 128, 0)"}
        self.ss = [
            {"width": "150px", "height": "100px", "position": "relative", "background-color": "rgb(255, 0, 0)"},
            {"display": "grid-lanes", "grid-template-columns": "50px 100px", "left": "0px",
             "top": "0px", "position": "absolute", "fit-tolerance": "0px"},
            {"grid-column-start": "1", "width": "50px", "height": "100px", **green},
            {"display": "grid", "grid-template-rows": "subgrid", "grid-template-columns": "auto",
             "writing-mode": "vertical-rl", "overflow-x": "hidden", "overflow-y": "hidden"},
            {"writing-mode": "vertical-rl", "aspect-ratio": "2 / 1", "height": "100%", **green},
        ]

    def test_subgrid_inherits_placed_tracks_not_wrapper(self):
        row, layers = lanes_frames.request(self.ns, self.ss, 0, False)
        self.assertEqual(layers, [[0, 0, 150, 100, 255, 0, 0]])
        self.assertTrue(row["context"]["lane_intrinsic"])
        self.assertNotIn("width", row["context"])
        item = row["children"][1]
        self.assertTrue(item["hidden"] and item["scrollable_x"] and item["scrollable_y"])
        self.assertIn("grid-template-rows:subgrid", item["template"])
        leaf, = item["children"]
        self.assertEqual(leaf["height_percent"], 100)
        self.assertEqual(leaf["declarations"], "aspect-ratio:2 / 1")
        self.assertNotIn("width", leaf)
        self.assertEqual(self.ss[1]["position"], "absolute")
        self.assertEqual(self.ss[3]["overflow-x"], "hidden")

    def test_reject_unmodeled_wrapper_geometry_and_clips(self):
        for i, key, value in ((0, "padding-left", "1px"), (1, "left", "10px"), (1, "bottom", "0px"),
                              (2, "position", "relative"), (3, "border-left-width", "2px"),
                              (3, "overflow-x", "scroll"), (4, "z-index", "-1")):
            with self.subTest(key=key):
                styles = [s.copy() for s in self.ss]
                styles[i][key] = value
                with self.assertRaises(ValueError):
                    lanes_frames.request(self.ns, styles, 0, False)


if __name__ == "__main__":
    unittest.main()
