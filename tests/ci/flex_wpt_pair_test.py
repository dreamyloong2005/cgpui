"""Paired native controls: a static reference must not seed the subject."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_pair, flow_pair_source, flow_pair_boxes, flows, protocol


class PairedTests(unittest.TestCase):
    def test_orthogonal_wrapper_is_not_a_normal_flow_control(self):
        nodes = [dict(tag="div", text="", parent=-1, offsets=[0]), dict(tag="div", text="", parent=0)]
        styles = [{"writing-mode": "vertical-lr"}, dict(display="flex", width="100px", height="50px")]
        for control in (False, True):
            boxes, _ = flow_pair_boxes.build(dict(start=0, nodes=nodes, control=control), styles)
            self.assertEqual(boxes[0]["width"], 100)

    def test_top_requires_the_real_flush_and_target(self):
        nodes = [dict(attrs={"id": "box"})]
        script = "document.body.offsetTop; document.getElementById('box').style.top='8px';"
        initial, final = flow_pair_source._update(script, nodes, "")
        self.assertEqual(initial, nodes)
        self.assertEqual(final[0]["style_changes"], [["top", "8px"]])
        for program in (script + "go();", script.replace("box", "wrong"), script.split(";", 1)[1]):
            with self.assertRaises(ValueError):
                flow_pair_source._update(program, nodes, "")

    def test_labels_and_boxes_are_independently_compared(self):
        leaf = dict(tag="div", text="A", parent=0, attrs={}, default_family="Times New Roman")
        doc = dict(start=0, nodes=[dict(tag="div", text="", parent=-1, attrs={}), leaf])
        styles = [dict(display="flex"), {"background-color": "rgb(12, 13, 14)"}]
        boxes, layers = flow_pair_boxes.build(doc, styles)
        case = dict(kind="flows", comparison="paired-native-boxes-and-ink", boxes=boxes+deepcopy(boxes),
                    layers=layers, expected=deepcopy(layers))
        initial = protocol.requests(case)
        case["boxes"][1]["width"] = 60
        self.assertEqual(initial[0], protocol.requests(case)[0])
        self.assertNotEqual(initial[1], protocol.requests(case)[1])
        one = [[0, 0, 60, 40], [30, 10, 20, 15]]
        frames = [one, deepcopy(one)]
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[1][1][0] += 1
        self.assertEqual(flows.compare(case, frames)["status"], "failed")
        case["expected"][0]["ink"][1]["text"] = "B"
        self.assertEqual(flow_pair.compare(case, [one, one])["status"], "failed")

    def test_static_control_is_fresh_and_not_cropped(self):
        node = dict(tag="div", text="", parent=-1, attrs={})
        styles = [dict(display="flex", height="800px", **{"background-color": "rgb(0, 128, 0)"})]
        boxes, layers = flow_pair_boxes.build(dict(start=0, nodes=[node]), styles)
        case = dict(kind="flows", comparison="paired-native-boxes-and-ink", boxes=boxes+deepcopy(boxes),
                    before=[dict(boxes[0], height=300)], layers=layers, expected=deepcopy(layers))
        test, control = protocol.requests(case)
        self.assertTrue(test.startswith("relayout ") and control.startswith("layout "))
        self.assertNotIn("height 300", control)
        frames = [[[0, 0, 600, 800]], [[0, 0, 600, 800]]]
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[0][0][3] -= 1
        self.assertEqual(flows.compare(case, frames)["differing_pixels"], 600)

    def test_multiword_label_is_not_truncated_at_64_bytes(self):
        text = "abc " * 22 + "end"
        leaf = dict(tag="div", text=text, parent=0, attrs={}, default_family="Times New Roman")
        box, _ = flow_pair_boxes._item(leaf, {}, dict(display="flex"), False)
        self.assertEqual(box["text_char_90"], ord("d"))
        with self.assertRaises(ValueError):
            flow_pair_boxes._item(dict(leaf, text=text*2), {}, dict(display="flex"), False)

    def test_same_word_origin_with_clipped_ink_is_not_equal(self):
        leaf = dict(tag="div", text="YY", parent=0, attrs={})
        doc = dict(start=0, nodes=[dict(tag="div", text="", parent=-1, attrs={}), leaf])
        styles = [dict(display="flex"), {"font-family": "Ahem", "font-size": "10px",
                                       "overflow-x": "hidden", "overflow-y": "hidden"}]
        boxes, layers = flow_pair_boxes.build(doc, styles)
        case = dict(kind="flows", comparison="paired-native-boxes-and-ink", boxes=boxes+deepcopy(boxes),
                    layers=layers, expected=deepcopy(layers))
        frames = [[[0, 0, 80, 30], [0, 0, 20, 9]], [[0, 0, 80, 30], [0, 0, 20, 10]]]
        self.assertEqual(flows.compare(case, frames)["differing_pixels"], 20)
        frames[0][1][-1] = 25
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
