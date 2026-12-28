"""Ensure diagram comparisons use only native layout, including overflow."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, square, square_boxes, square_images
from flex_wpt_support.square_mutations import snapshots


class SquareTests(unittest.TestCase):
    def setUp(self):
        self.source = dict(nodes=[dict(tag="p", text="Caption", attrs={}, parent=-1),
                                  dict(tag="div", text="", attrs={}, parent=-1),
                                  dict(tag="div", text="", attrs={}, parent=1)])
        self.styles = [{}, {"display": "flex", "width": "40px", "height": "30px",
                            "background-color": "rgb(255, 0, 0)"},
                       {"flex-grow": "1", "background-color": "rgb(0, 128, 0)"}]

    def diagram(self):
        boxes, layers = square_boxes.build(1, self.source, self.styles, {})
        return dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 40, 30, 0x008000]])

    def test_external_reference_is_independent(self):
        case = self.diagram()
        frames = [[[0, 0, 40, 30], [0, 0, 40, 30]]]
        self.assertEqual(square.compare(case, frames)["status"], "passed")
        modified = deepcopy(case)
        modified["expected"][0][2] = 39
        self.assertEqual(protocol.requests(case), protocol.requests(modified))
        self.assertEqual(square.compare(modified, frames)["differing_pixels"], 30)
        frames[0][1][2] = 39
        self.assertEqual(square.compare(case, frames)["first_difference"], [39, 0])

    def test_mutations_keep_each_forced_layout_distinct(self):
        nodes = [dict(attrs={"id": "flex"})]
        stages = snapshots('''window.onload = (event) => {
            flex.style.width = "50px"; flex.offsetTop;
            flex.style.width = "auto"; flex.offsetTop;
            document.documentElement.classList.remove("reftest-wait")
        }''', nodes, True)
        self.assertNotIn("style_changes", nodes[0])
        self.assertEqual([step[0]["style_changes"] for step in stages[1:]],
                         [[["width", "50px"]], [["width", "auto"]]])
        script = '''/* flush */ document.documentElement.offsetHeight;
            /* write */ document.getElementById("flex").style.inlineSize = "100px";'''
        self.assertEqual(snapshots(script, nodes)[1][0]["style_changes"], [["inline-size", "100px"]])
        with self.assertRaises(ValueError):
            snapshots(script + "runUnknownCode()", nodes)
        for prefix in ("", 'const flex = document.getElementById("flex");'):
            result = snapshots(prefix + 'flex.offsetTop; flex.style.height="50px"', nodes)
            self.assertEqual(result[1][0]["style_changes"], [["height", "50px"]])
        with self.assertRaises(ValueError):
            snapshots('other.offsetTop; flex.style.height="50px"', nodes)

    def test_overflow_requires_actual_clipping(self):
        frames = [[[0, 0, 40, 30], [0, 0, 41, 30]]]
        self.assertEqual(square.compare(self.diagram(), frames)["status"], "failed")
        self.styles[1].update({"overflow-x": "hidden", "overflow-y": "hidden"})
        self.assertEqual(square.compare(self.diagram(), frames)["status"], "passed")

    def test_missing_rectangles_and_invalid_colors_do_not_pass(self):
        for result in [[], [("ok", "0 0 40 30")], [("ok", "0 0 40 30 0 0 nan 30")]]:
            with self.assertRaises(ValueError):
                evaluate.compare(self.diagram(), result)
        case = self.diagram()
        case["layers"][0]["ink"][1]["fill"] = 0x1000000
        self.assertEqual(square.compare(case, [[[0, 0, 40, 30], [0, 0, 40, 30]]])["status"], "failed")
        for raw in ("rgb(256, 0, 0)", "rgba(0, 0, 0, .5)"):
            with self.assertRaises(ValueError):
                square_boxes.color(raw)

    def test_only_uniform_complete_svg_content_is_accepted(self):
        data = "data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' width='8' height='4'>"
        data += "<rect width='8' height='4' fill='green'/></svg>"
        size, color = square_images.svg(data)
        self.assertEqual((size["image_width"], size["image_height"], color), (8, 4, 0x008000))
        with self.assertRaises(ValueError):
            square_images.svg(data.replace("rect width='8'", "rect width='7'"))

    def test_padding_keeps_both_terms_until_real_layout(self):
        self.styles[2]["padding-right"] = "calc(100% - 25px)"
        child = self.diagram()["boxes"][0]["children"][0]
        self.assertEqual(child["padding_percent_right"], 100)
        self.assertEqual(child["padding_pixels_right"], -25)
        self.assertNotIn("padding_right", child)

    def test_empty_line_preserves_strut_not_child_geometry(self):
        self.styles[2].update({"font-size": "0px", "line-height": "80px"})
        self.source["nodes"][2]["offsets"] = [0]
        self.source["nodes"].append(dict(tag="div", text="", attrs={}, parent=2))
        self.styles.append({"display": "inline-block"})
        child = self.diagram()["boxes"][0]["children"][0]
        self.assertEqual(child["empty_line_height"], 80)
        self.assertNotIn("height", child["children"][0])
        self.styles[3]["width"] = "10px"
        with self.assertRaises(ValueError):
            self.diagram()

    def test_table_host_keeps_cells_distinct_from_flex_items(self):
        self.styles[2]["display"] = "table"
        self.source["nodes"].append(dict(tag="div", text="", attrs={}, parent=2))
        self.styles.append({"display": "table-cell", "width": "15px"})
        table = self.diagram()["boxes"][0]["children"][0]
        self.assertEqual(table["table_role"], 1)
        self.assertEqual(table["children"][0]["table_role"], 2)
        self.assertNotIn("width", table)

    def test_reference_and_caption_validation(self):
        self.assertFalse(square.supports({"type": "reftest", "references": [["other", "=="]]}))
        self.styles[0]["transform"] = "translateX(1px)"
        with self.assertRaises(ValueError):
            self.diagram()
