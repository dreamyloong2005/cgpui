"""Only a solid root background may be clipped to the measured content box."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, diagram, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


def node(parent=-1):
    return dict(parent=parent, tag="div", text="", attrs={}, line=1)


def style():
    return {"display": "inline-grid", "background-color": "rgb(211, 211, 211)",
            "background-clip": "content-box", "border-left-style": "solid",
            "border-left-width": "2px", "padding-left": "7px", "padding-bottom": "5px"}


class ContentBackgroundTest(unittest.TestCase):
    def test_root_fill_is_distinct_and_keeps_native_box_edges(self):
        source = style()
        child = {"background-color": "rgb(0, 255, 0)"}
        actual = diagram.request([node(), node(0)], [source, child], 0)
        ctx = actual["context"]
        self.assertEqual([ctx["content_fill_" + c] for c in "rgb"], [211]*3)
        self.assertNotIn("fill_r", ctx)
        self.assertNotIn("width", ctx)
        self.assertEqual((ctx["border_left"], ctx["padding_left"], ctx["padding_bottom"]), (2, 7, 5))
        self.assertEqual(actual["children"][0]["fill_g"], 255)
        self.assertNotIn("content_fill_g", actual["children"][0])
        source.pop("background-clip")
        regular = diagram.request([node(), node(0)], [source, child], 0)
        self.assertNotEqual(protocol.request(0, actual), protocol.request(0, regular))
        self.assertIn("fill_r", regular["context"])
        self.assertNotIn("content_fill_r", regular["context"])

    def test_does_not_clip_unverified_diagrams(self):
        for patch in ({"background-clip": "content-box, border-box"}, {"background-clip": "padding-box"},
                      {"background-color": "transparent"}, {"background-image": "linear-gradient(red, blue)"}):
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                diagram.request([node()], [style() | patch], 0)
        with self.assertRaisesRegex(ValueError, "background-clip"):
            diagram.request([node(), node(0)], [{"display": "grid"}, style()], 0)
        with self.assertRaisesRegex(ValueError, "background-clip"):
            diagram.request([node(), node(0)], [{}, style()], 1)
        with self.assertRaisesRegex(ValueError, "multiple"):
            diagram.request([node(), node()], [style(), style()], 0)

    @unittest.skipUnless(GRID.is_dir() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_native_lane_pair_preserves_nonuniform_frames(self):
        prefix = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
        names = [prefix + path + ".html" for path in ("column/grid-lanes-subgrid-001a",
                                                      "row/grid-lanes-subgrid-002c")]
        refs = [n.replace(".html", "-ref.html") for n in names]
        files = inventory.inventory(GRID, names + refs)
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        for name in names:
            row, = results[name]
            self.assertEqual(row["kind"], "reftest", row)
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
            for side in (row, row["reference_case"]):
                ctx = side["context"]
                self.assertEqual(ctx["content_fill_r"], 211)
                self.assertNotIn("fill_r", ctx)
                self.assertEqual([ctx["border_" + s] for s in diagram.SIDES], [3, 5, 1, 1])
                self.assertEqual([ctx["padding_" + s] for s in diagram.SIDES], [1, 3, 5, 7])
                self.assertIn("fill_r", side["children"][0])


if __name__ == "__main__":
    unittest.main()
