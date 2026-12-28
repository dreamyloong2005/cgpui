"""Regression controls for block, percentage and intrinsic sizing in solid diagrams."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import protocol, square, square_boxes, square_paint, square_raster
from flex_wpt_support.square_mutations import snapshots


def fixture(*parents):
    return dict(nodes=[dict(tag="div", parent=p, text="", attrs={}) for p in parents])


class FlowTests(unittest.TestCase):
    def test_intrinsic_block_remains_a_live_native_node(self):
        source = fixture(-1, 0, 1)
        source["nodes"][0]["attrs"]["id"] = "target"
        script = "document.body.offsetTop; document.getElementById('target').style.height='86px';"
        before, after = snapshots(script, source["nodes"])
        styles = [{"height": "41px", "width": "min-content"}, {"display": "flex", "height": "100%"},
                  {"aspect-ratio": "2 / 1"}]
        start, _ = square_boxes.build(0, dict(nodes=before), styles, {})
        styles[0]["height"] = after[0]["style_changes"][0][1]
        end, layers = square_boxes.build(0, dict(nodes=after), styles, {})
        case = dict(kind="square", before=start, boxes=end, layers=layers, expected=[[0, 0, 91, 86, 1]])
        square_paint.prepare(case)
        command, = protocol.requests(case)
        self.assertTrue(command.startswith("relayout "))
        self.assertEqual(command.count("width_min_content 1"), 2)
        self.assertEqual(command.count("height_percent 100"), 2)
        self.assertEqual(command.count("ratio 2"), 2)
        self.assertIn("height 41", command)
        self.assertIn("height 86", command)
        changed = deepcopy(case)
        changed["expected"][0][2] = 107
        self.assertEqual(protocol.requests(changed), [command])

    def test_bare_inline_only_splits_around_block_children(self):
        source = fixture(-1, 0, 1, 2)
        source["nodes"][2]["tag"] = "span"
        styles = [dict(display="flex"), {}, dict(display="inline"), dict(height="100%")]
        boxes, _ = square_boxes.build(0, source, styles, {})
        self.assertEqual(boxes[0]["children"][0]["children"][0]["height_percent"], 100)
        styles[2]["padding-left"] = "3px"
        with self.assertRaises(ValueError):
            square_boxes.build(0, source, styles, {})

    def test_wrapper_cannot_replace_the_flex_subject(self):
        with self.assertRaisesRegex(ValueError, "no CSS Flex"):
            square_boxes.build(0, fixture(-1, 0), [dict(width="50px"), {}], {})

    def test_nested_clip_does_not_conceal_unrelated_spill(self):
        nodes = fixture(-1, 0, 1, 0)
        styles = [dict(display="flex"), {"overflow-x": "hidden", "overflow-y": "hidden"},
                  {"background-color": "rgb(0, 128, 0)"}, {"background-color": "rgb(255, 0, 0)"}]
        boxes, layers = square_boxes.build(0, nodes, styles, {})
        case = dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 12, 10, 0x008000]])
        frames = [[[0, 0, 20, 10], [0, 0, 12, 10], [0, 0, 20, 10], [12, 0, 0, 10]]]
        self.assertEqual(square.compare(case, frames)["status"], "passed")
        frames[0][3][2] = 1
        self.assertEqual(square.compare(case, frames)["differing_pixels"], 10)

    def test_gradient_uses_actual_frame_and_original_stops(self):
        gradient = "linear-gradient(rgb(0, 0, 0) 25%, rgb(0, 128, 0) 25%)"
        colors = square_raster.gradient(gradient, square_boxes.color)
        commands = square_raster.draw([[0, 0, 4, 16]], [dict(gradient=colors, edges={})], 0, 0)
        self.assertEqual(commands, [[0, 0, 4, 4, 0], [0, 4, 4, 12, 0x008000]])
        with self.assertRaises(ValueError):
            square_raster.gradient(gradient.replace("25%", "50%", 1), square_boxes.color)
