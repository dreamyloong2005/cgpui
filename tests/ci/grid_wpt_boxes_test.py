"""Check computed-box translation without running Chromium or WPT scripts."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import boxes, measurements


class GridWptBoxesTest(unittest.TestCase):
    def test_logical_size_keywords_remain_intrinsic(self):
        style = {"display": "grid", "width": "fit-content", "height": "min-content"}
        for mode in ("horizontal-tb", "vertical-rl", "vertical-lr"):
            with self.subTest(mode=mode):
                style["writing-mode"] = mode
                css = boxes.template(style)
                if mode == "horizontal-tb":
                    self.assertIn(";inline-size:fit-content", css)
                    self.assertIn(";block-size:min-content", css)
                else:
                    self.assertIn(";block-size:fit-content", css)
                    self.assertIn(";inline-size:min-content", css)
                box = boxes.root_box(style, {"width": "300px", "height": "200px"})
                self.assertNotIn("width", box)
                self.assertNotIn("height", box)

    def test_simple_items_do_not_silently_drop_intrinsic_sizes(self):
        for axis in boxes.SIDES:
            for size in ("min-content", "max-content", "fit-content", "stretch"):
                self.assertEqual(boxes.dimensions({axis: size}), {"declarations": f"{axis}:{size}"})
            self.assertEqual(boxes.dimensions({"min-" + axis: "min-content"}),
                             {"declarations": f"min-{axis}:min-content"})
            with self.assertRaisesRegex(ValueError, "fit-content"):
                boxes.dimensions({axis: "fit-content(10px)"})

    def test_item_max_content_minima_keep_native_measurements(self):
        nodes = [dict(parent=-1, tag="div", line=1, attrs={}, text=""),
                 dict(parent=0, tag="div", line=2, attrs={"data-expected-width": "191"},
                      text="XXX XX")]
        styles = [{"display": "grid", "selected": True, "grid-template-columns": "minmax(auto, 0px)"},
                  {"font-family": "Ahem", "font-size": "25px", "line-height": "25px",
                   "min-width": "max-content", "min-height": "max-content", "grid-row-start": "1",
                   "margin-left": "14px", "margin-right": "10px", "padding-left": "20px",
                   "padding-right": "9px", "border-left-width": "9px", "border-right-width": "3px"}]
        case, = measurements.Layout(nodes, styles).cases()
        self.assertEqual(case["kind"], "geometry")
        child, = case["children"]
        self.assertCountEqual(child["declarations"].split(";"), [
            "grid-row-start:1", "min-width:max-content", "min-height:max-content"])
        self.assertNotIn("min_width", child)
        self.assertNotIn("min_height", child)
        self.assertEqual((child["word_0"], child["word_1"]), (75, 50))
        self.assertEqual((child["padding_left"], child["padding_right"]), (29, 12))
        self.assertEqual((child["margin_left"], child["margin_right"]), (14, 10))
        self.assertEqual(case["checks"][0]["authored"], "191")

    def test_intrinsic_minimum_cannot_discard_an_unmeasured_label(self):
        parent = {"grid-auto-rows": "10px", "grid-auto-columns": "10px"}
        for axis in boxes.SIDES:
            style = {"width": "10px", "height": "10px", "min-" + axis: "max-content"}
            self.assertFalse(boxes.fixed_item_label("longword", style, parent))
            with self.assertRaisesRegex(ValueError, "max-content"):
                boxes.dimensions(style, root=True)
            for size in ("min-content", "max-content", "fit-content", "stretch"):
                cap = {"max-" + axis: size, "box-sizing": "border-box", "padding-left": "20px"}
                self.assertEqual(boxes.dimensions(cap), {"declarations": f"max-{axis}:{size}", "padding_left": 20})
                if size != "stretch":
                    self.assertFalse(boxes.fixed_item_label("longword", cap | {"width": "8px", "height": "8px"},
                                                            parent))
            with self.assertRaisesRegex(ValueError, "max-content"):
                boxes.dimensions({"max-" + axis: "max-content"}, root=True)

    def test_limits_require_definite_external_parent(self):
        style = {"display": "grid", "min-width": "50%", "max-height": "80%", "padding-top": "5px"}
        parent = {"width": "600px", "height": "250px"}
        self.assertEqual(boxes.root_box(style, parent), {
            "padding_top": 5, "width": 600, "min_width": 300, "max_height": 205})
        for other in ({}, dict(parent, display="flex"), dict(parent, height="auto")):
            with self.assertRaises(ValueError):
                boxes.root_box(style, other)

    def test_insets_retain_grid_area_percentages(self):
        offsets = {"left": "-10%", "top": "calc(5% + 2px)", "right": "0px"}
        for position in ("relative", "absolute"):
            child = boxes.dimensions(dict(offsets, position=position))
            self.assertCountEqual(child["declarations"].strip(";").split(";"),
                                  ["left:-10%", "top:calc(5% + 2px)"])
            self.assertEqual(child["right"], 0)
            self.assertNotIn("top", child)
            self.assertNotIn("left", child)
            self.assertEqual("absolute" in child, position == "absolute")
        self.assertEqual(boxes.dimensions(offsets), {"declarations": ""})

    def test_calculated_limits_only_resolve_on_definite_external_axes(self):
        style = {"display": "grid", "max-width": "calc(40% + 60px)",
                 "max-height": "calc(275px - 30%)", "min-height": "calc(10% - 99px)"}
        parent = {"width": "600px", "height": "250px"}
        self.assertEqual(boxes.root_box(style, parent),
                         dict(width=600, max_width=300, max_height=200, min_height=0))
        for other in ({}, dict(parent, display="flex"), dict(parent, height="auto")):
            with self.assertRaises(ValueError):
                boxes.root_box(style, other)
        self.assertEqual(boxes.dimensions(style)["declarations"],
                         "max-width:calc(40% + 60px);min-height:calc(10% - 99px);"
                         "max-height:calc(275px - 30%)")

    def test_normal_flow_only_fills_a_parallel_inline_axis(self):
        style = {"display": "grid", "writing-mode": "vertical-lr", "width": "fit-content"}
        parent = {"width": "20px", "height": "10px"}
        self.assertNotIn("height", boxes.root_box(style, parent))
        parent["writing-mode"] = "vertical-rl"
        self.assertEqual(boxes.root_box(style, parent)["height"], 10)


if __name__ == "__main__":
    unittest.main()
