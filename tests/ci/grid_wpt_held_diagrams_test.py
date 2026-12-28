"""Reference floats must not supply native track or item dimensions."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import held_diagrams as held, protocol, reftest


def node(parent, line):
    return dict(tag="div", text="", parent=parent, line=line)


class HeldTest(unittest.TestCase):
    def setUp(self):
        frame = {"width": "90px", "height": "25px", "border-bottom-width": "2px",
                 "border-bottom-style": "solid", "border-bottom-color": "rgb(80, 90, 100)"}
        root = {"display": "grid", "grid-template-columns": "repeat(auto-fill, [x] 30px)",
                "grid-template-rows": "8px 8px", "row-gap": "2px"}
        mark = {"background-color": "rgb(0, 128, 0)"}
        first = {**mark, "grid-column-start": "2 x"}
        second = {**mark, "grid-column-start": "1", "grid-row-start": "2"}
        self.nodes = [node(p, i) for i, p in enumerate([-1, 0, 1, 1, -1, 4, 5])]
        self.styles = [frame, root, first, second, frame, root, first]
        tile = {**mark, "width": "30px", "height": "8px", "float": "left"}
        first = {**tile, "margin-left": "30px"}
        self.ref = [node(p, i) for i, p in enumerate([-1, 0, 1, 0, 3, -1, 5, 6])]
        self.golden = [frame, {}, first, {"clear": "left", "padding-top": "2px"},
                       tile, frame, {}, first]

    def requests(self):
        return held.requests(self.nodes, self.styles, self.ref, self.golden, "ref", reftest.caption)

    def test_absolute_floats_and_clearance(self):
        self.assertTrue(held.matches(self.nodes, self.styles))
        a, b = self.requests()
        self.assertEqual((a["held_tile"], b["held_tile"]), (0, 1))
        self.assertEqual(a["context"]["width"], 90)
        self.assertNotIn("height", a["context"])
        self.assertNotIn("width", a["children"][0])
        self.assertIn("repeat(auto-fill", a["declarations"])
        self.assertEqual(a["expected_rectangles"], [[0, 25, 90, 2, 80, 90, 100],
                                                    [30, 0, 30, 8, 0, 128, 0],
                                                    [0, 10, 30, 8, 0, 128, 0]])
        ink = "30 0 30 8 0 128 0 0 10 30 8 0 128 0"
        self.assertEqual(reftest.compare(a, ink)["status"], "passed")
        self.assertEqual(reftest.compare(a, "")["status"], "failed")
        self.golden[2]["margin-left"] = "31px"
        shifted, _ = self.requests()
        self.assertEqual(protocol.request(0, shifted), protocol.request(0, a))
        self.assertEqual(reftest.compare(shifted, ink)["differing_pixels"], 16)

    def test_invalid_flows_reject_entire_source(self):
        for i, change in ((0, {"height": "24px"}), (2, {"width": "70px"}),
                          (2, {"float": "right"}), (3, {"clear": "none"}),
                          (4, {"height": "18px"}), (7, {"margin-left": "-3px"})):
            self.setUp()
            self.golden[i] = self.golden[i] | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.requests()

    def test_only_nonpainting_inheritance_wrapper(self):
        nodes = [node(-1, 1), node(0, 2), node(1, 3)]
        styles = [{"grid-template-areas": '"foo"'}, {"display": "grid"}, {}]
        self.assertTrue(held.plain(nodes, styles, 0))
        styles[0]["height"] = "20px"
        self.assertFalse(held.plain(nodes, styles, 0))

    def test_ownership(self):
        self.assertLessEqual(len(Path(held.__file__).read_text().splitlines()), 130)


if __name__ == "__main__":
    unittest.main()
