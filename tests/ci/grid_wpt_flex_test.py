"""Flex content is measured natively, not inferred from data-* or browser boxes."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, measurements, protocol


class FlexContentTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag=tag, parent=i-1, line=i+1, attrs={}, text="")
                      for i, tag in enumerate(("div", "div", "div", "span"))]
        self.nodes[1]["attrs"]["data-offset-y"] = "99"
        self.styles = [
            {"display": "grid", "position": "relative", "align-items": "baseline"},
            {"display": "flex", "selected": True, "width": "60px",
             "flex-direction": "row-reverse", "flex-wrap": "wrap-reverse",
             "column-gap": "8px", "row-gap": "4px"},
            {"line-height": "0px", "align-self": "last baseline", "margin-top": "3px"},
            {"display": "inline-block", "width": "40px", "height": "20px"}]

    def run_case(self):
        case, = measurements.Layout(self.nodes, self.styles).cases()
        return case

    def test_only_authored_content_crosses_the_wire(self):
        case = self.run_case()
        self.assertEqual(case["kind"], "geometry", case)
        box, = case["children"]
        self.assertEqual(box["flex_count"], 1)
        self.assertEqual((box["main_gap"], box["cross_gap"]), (8, 4))
        self.assertTrue(box["reverse_main"] and box["reverse_lines"])
        self.assertEqual((box["inline_0"], box["block_0"], box["before_0"]), (40, 20, 3))
        self.assertEqual(box["group_0"], 2)
        self.assertNotIn("baseline_y", box)
        self.nodes[1]["attrs"]["data-offset-y"] = "777"
        self.assertEqual(protocol.request(0, case), protocol.request(0, self.run_case()))

    def test_vertical_column_transposes_axes(self):
        for style in self.styles:
            style["writing-mode"] = "vertical-rl"
        self.styles[1]["flex-direction"] = "column"
        self.styles[2] = {"writing-mode": "vertical-rl", "line-height": "0px"}
        box, = self.run_case()["children"]
        self.assertTrue(box["column"] and box["vertical_rl"])
        self.assertEqual((box["main_gap"], box["cross_gap"]), (4, 8))
        self.assertEqual((box["inline_0"], box["block_0"]), (20, 40))

    def test_single_empty_block_intrinsic_height_and_percentage_stay_independent(self):
        self.nodes[3]["tag"] = "div"
        self.styles[1:] = [{"display": "flex", "height": "100%", "selected": True},
                           {}, {"height": "53px"}]
        box, = self.run_case()["children"]
        self.assertEqual((box["inline_0"], box["block_0"], box["height_percent"]), (0, 53, 100))
        self.nodes[3]["text"] = "non-empty"
        self.assertEqual(self.run_case()["kind"], "unsupported")

    def test_reject_unsupported_formatting_and_dynamic_wrap(self):
        for index, key, value in [(1, "width", "50%"), (1, "justify-content", "center"),
                                 (2, "line-height", "10px"), (2, "flex-grow", "2"),
                                 (2, "margin-top", "auto"), (3, "width", "min-content"),
                                 (3, "writing-mode", "vertical-lr"), (3, "position", "absolute")]:
            with self.subTest(index=index, key=key):
                self.setUp()
                self.styles[index][key] = value
                self.assertEqual(self.run_case()["kind"], "unsupported")
        self.setUp()
        del self.styles[1]["width"]
        self.assertEqual(self.run_case()["kind"], "unsupported")

    def test_adapter_ownership(self):
        self.assertTrue({"flex-grow", "flex-direction", "flex-wrap"} <= set(cascade.PROPERTIES))
        self.assertTrue((ROOT / "scripts/dev/grid_wpt_support/flex_items.py").is_file())
        self.assertTrue((ROOT / "tests/ui/grid_wpt_flex.hpp").is_file())
        self.assertNotIn("struct FlexLine", (ROOT / "tests/ui/grid_wpt_boxes.hpp").read_text())


if __name__ == "__main__":
    unittest.main()
