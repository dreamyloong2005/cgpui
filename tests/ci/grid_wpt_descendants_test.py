"""Intrinsic descendant fixtures do not use reference geometry or a browser."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support.descendants import content


def run(styles, tags=None, text="", children=None):
    nodes = [dict(tag=t, text="", attrs={"data-expected-width": "9999"})
             for t in tags or ["div"] * len(styles)]
    nodes[0]["text"] = text
    if children is None:
        children = {0: list(range(1, len(styles)))}
    return content(0, nodes, styles, children)


def square(side):
    return {"display": "inline-block", "width": f"{side}px", "height": f"{side}px"}


class DescendantsTest(unittest.TestCase):
    def test_empty_blocks_size_from_own_content_and_edges(self):
        result = run([{}, {"height": "18px", "width": "6px", "padding-left": "2px"},
                      {"height": "10px", "width": "20px", "box-sizing": "border-box",
                       "border-left-width": "5px", "padding-top": "4px"}])
        self.assertEqual((result["min_content"], result["max_content"]), (20, 20))
        self.assertEqual(result["line_height"], 28)
        self.assertNotIn("baseline_y", result)
        self.assertEqual(run([{}, {"width": "30px"}])["line_height"], 0)
        self.assertEqual(run([{}, {"height": "12px"}])["max_content"], 0)
        self.assertEqual(run([{}, {"width": "100%", "height": "50%"}])["max_content"], 0)

    def test_out_of_flow_does_not_inflate_text(self):
        style = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px"}
        result = run([style, {"position": "absolute", "width": "500px"}], text="X XX")
        self.assertEqual((result["min_content"], result["max_content"]), (20, 40))
        result = run([style, {**square(50), "height": "0px"}])
        self.assertEqual((result["max_content"], result["line_height"]), (50, 10))
        self.assertEqual(result["baseline_y"], 8)

    def test_inline_block_forced_lines_and_vertical_baselines(self):
        for mode, first, last in ((None, 10, 40), ("vertical-rl", 35, 15),
                                  ("vertical-lr", 5, 25)):
            wm = {"writing-mode": mode} if mode else {}
            result = run([{"line-height": "0px", **wm}, {**square(10), **wm}, {},
                          {**square(30), **wm}], ["div", "span", "br", "span"], "\0")
            axis = "baseline_x" if mode else "baseline_y"
            self.assertEqual((result[axis], result["last_" + axis]), (first, last))
            self.assertEqual((result["max_content"], result["line_height"]), (30, 40))

    def test_clamped_lines_and_hidden_overflow(self):
        item = {"line-height": "0px", "display": "flow-root", "-webkit-line-clamp": "1"}
        result = run([item, square(20), {}, square(20)], ["div", "span", "br", "span"])
        self.assertEqual((result["line_height"], result["last_baseline_y"]), (20, 20))
        item = {"height": "50px", "overflow-y": "hidden", "line-height": "0px",
                "padding-top": "4px", "border-top-width": "2px", "padding-bottom": "5px"}
        for margin, offset in (("-100px", -6), ("10px", 30), ("100px", 55)):
            result = run([item, {"margin-top": margin, "line-height": "0px"}, square(20)],
                         children={0: [1], 1: [2]})
            self.assertEqual(result["baseline_y"], offset)

    def test_line_clamp_counts_hard_breaks_across_plain_wrappers(self):
        item = {"line-height": "0px", "display": "flow-root", "-webkit-line-clamp": "3"}
        block = {"line-height": "0px"}
        styles = [item, square(10), {}, {**block, "display": "inline"}, square(20),
                  block, square(30), {}, square(40)]
        tags = ["div", "span", "br", "i", "span", "div", "span", "br", "span"]
        children = {0: [1, 2, 3], 3: [4, 5], 5: [6, 7, 8]}
        result = run(styles, tags, children=children)
        self.assertEqual((result["line_height"], result["last_baseline_y"]), (60, 60))
        styles[5]["padding-top"] = "10px"
        with self.assertRaises(ValueError):
            run(styles, tags, children=children)

    def test_reject_indeterminate_metrics(self):
        for child in ({"display": "flex"}, {"float": "left"}, {"column-count": "2"},
                      {"width": "30vw"}, {"::before": {}}, {"writing-mode": "vertical-rl"}):
            with self.subTest(child=child), self.assertRaises(ValueError):
                run([{}, child])
        with self.assertRaises(ValueError):
            run([{}, square(10), square(20)])
        with self.assertRaises(ValueError):
            run([{}, {"height": "20px"}], text="mixed")


if __name__ == "__main__":
    unittest.main()
