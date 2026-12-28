"""Static CSS diagram underlay extraction tests; no WPT runtime or network."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import backdrop, diagram, pixels


def node(parent, tag="div"):
    return dict(parent=parent, tag=tag, attrs={}, text="", line=1)


class BackdropTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [node(-1, "p"), node(0, "strong"), node(-1), node(2),
                      node(-1), node(4), node(5)]
        self.nodes[0]["text"] = "Test passes if..."
        self.styles = [{}, {},
                       {"position": "absolute", "width": "100px", "height": "80px",
                        "z-index": "-1", "background-color": "rgb(0, 128, 0)"},
                       {"position": "absolute", "left": "37px", "top": "22px",
                        "width": "13px", "height": "10px", "background-color": "rgb(255,0,0)"},
                       {"display": "grid", "width": "100px", "height": "80px", "z-index": "1"},
                       {"display": "grid"}, {"background-color": "rgb(0,128,0)"}]

    def test_preserves_caption_and_reindexes_grid(self):
        original = deepcopy((self.nodes, self.styles))
        nodes, styles, start, paint = backdrop.peel(self.nodes, self.styles, 2)
        self.assertEqual((self.nodes, self.styles), original)
        self.assertEqual(start, 2)
        self.assertEqual(nodes[:2], self.nodes[:2])
        self.assertEqual([n["parent"] for n in nodes], [-1, 0, -1, 2, 3])
        self.assertEqual(paint, [[0, 0, 100, 80, 0, 128, 0], [37, 22, 13, 10, 255, 0, 0]])
        result = diagram.request(nodes, styles, start)
        self.assertEqual(result["kind"], "reftest")
        self.assertEqual(len(result["children"][0]["children"]), 1)

    def test_wrong_foreground_leaves_failure_visible(self):
        *_, paint = backdrop.peel(self.nodes, self.styles, 2)
        expected = [[0, 0, 100, 80, 0, 128, 0]]
        wrong = paint + [[38, 22, 13, 10, 0, 128, 0]]
        self.assertEqual(pixels.compare(wrong, expected)["differing_pixels"], 10)
        correct = paint + [[37, 22, 13, 10, 0, 128, 0]]
        self.assertEqual(pixels.compare(correct, expected)["status"], "passed")

    def test_plain_diagram_is_untouched(self):
        self.styles[2].pop("z-index")
        nodes, styles, start, paint = backdrop.peel(self.nodes, self.styles, 2)
        self.assertIs(nodes, self.nodes)
        self.assertIs(styles, self.styles)
        self.assertEqual((start, paint), (2, []))

    def test_reject_unverified_origin_layers_and_text(self):
        for index, change in [(2, {"left": "0px"}), (2, {"width": "100%"}),
                              (3, {"opacity": "0.5"}), (3, {"z-index": "1"}),
                              (4, {"margin-top": "3px"}), (6, {"z-index": "-2"})]:
            styles = deepcopy(self.styles)
            styles[index].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                backdrop.peel(self.nodes, styles, 2)
        self.nodes[3]["text"] = "word"
        with self.assertRaises(ValueError):
            backdrop.peel(self.nodes, self.styles, 2)


if __name__ == "__main__":
    unittest.main()
