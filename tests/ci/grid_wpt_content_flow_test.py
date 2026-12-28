"""Mixed direct text must reach native anonymous-item generation unchanged."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import content_flow, protocol, reftest


def tree(html):
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "case.html"
        path.write_text("<div></div>" + html, encoding="utf-8")
        return reftest.source(path, path.parent)["nodes"]


class ContentFlowTest(unittest.TestCase):
    def setUp(self):
        self.back = {"width": "40px", "height": "20px", "position": "absolute",
                     "z-index": "-1", "background-color": "rgb(255, 0, 0)"}
        self.font = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px",
                     "color": "rgb(0, 128, 0)"}
        self.grid = dict(self.font, display="grid")

    def test_text_not_turned_into_expected_boxes(self):
        nodes = tree("<div> A <span>B</span>C </div>\n<div>   <div>D</div> </div>")
        styles = [self.back, self.grid, self.font, self.grid, self.font]
        result, under = content_flow.request(nodes, styles, 0, False)
        self.assertEqual(under, [[0, 0, 40, 20, 255, 0, 0]])
        a, b = result["children"]
        self.assertEqual([box.get("declarations") for box in a["children"]], [" A ", None, "C "])
        self.assertEqual([box.get("declarations") for box in b["children"]], ["   ", None, " "])
        self.assertIn(protocol.encode(" A "), protocol.request(0, result))
        self.assertNotIn("word_0", a["children"][0])
        self.assertEqual(a["children"][1]["word_0"], 10)

    def test_inline_grid_requires_adjacency(self):
        grid = dict(self.grid, display="inline-grid")
        styles = [self.back, grid, grid]
        for gap in (" ", "\n", "  \t "):
            with self.assertRaises(ValueError):
                content_flow.request(tree(f"<div>A</div>{gap}<div>B</div>"), styles, 0, False)
        result, _ = content_flow.request(tree("<div>A</div><div>B</div>"), styles, 0, False)
        self.assertTrue(result["context"]["inline_line"])

    def test_nested_blocks_are_lines_not_grid_siblings(self):
        nodes = tree("<div><div>AB<div>CD</div></div></div><div>E</div>")
        styles = [self.back, self.grid, self.font, self.font, self.grid]
        result, _ = content_flow.request(nodes, styles, 0, False)
        item, = result["children"][0]["children"]
        self.assertEqual([item[f"word_{i}"] for i in range(3)], [20, -2, 20])
        styles[3] = dict(self.font, display="inline")
        result, _ = content_flow.request(nodes, styles, 0, False)
        self.assertEqual(result["children"][0]["children"][0]["word_0"], 40)

    def test_reject_unknown_ink_or_lost_layer(self):
        for text in ("p", "É", "two words", "A<!--gap-->B"):
            with self.assertRaises(ValueError):
                content_flow.request(tree(f"<div>{text}</div><div>C</div>"),
                                     [self.back, self.grid, self.grid], 0, False)
        with self.assertRaises(ValueError):
            content_flow.request(tree("<div>A</div><div>B</div>"),
                                 [dict(self.back, left="1px"), self.grid, self.grid], 0, False)


if __name__ == "__main__":
    unittest.main()
