"""Independent controls for document, iframe, and balanced-column fixtures."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_columns_item, flow_documents, flow_iframe_item, flow_root_node, protocol


class DocumentItems(unittest.TestCase):
    def test_root_explicit_and_implied_body_use_the_same_box(self):
        style = "display:flex;justify-content:center"
        outer = f'<!doctype html><html style="{style}">'
        rule = "<style>html{" + style + "}</style>"
        with TemporaryDirectory() as tmp, patch.object(flow_root_node, "label", return_value=dict(text_em=16)):
            path = Path(tmp) / "doc.html"

            def read(content):
                path.write_text(outer + content + "</html>", encoding="utf-8")
                return flow_documents.Document(path, [])

            ref = read(rule.replace("html", "div") + "<body><div>word</div></body>")
            explicit = flow_root_node.build(read(rule + "<body>word</body>"), ref, None)
            implied = flow_root_node.build(read(rule + "word"), ref, None)
        self.assertFalse(explicit["implied_body"])
        self.assertTrue(implied["implied_body"])
        self.assertEqual(explicit["boxes"], implied["boxes"])
        body, = implied["boxes"][0]["children"]
        self.assertEqual(body["margin_left"], 8)
        self.assertNotIn("margin_left", body["children"][0])
        box = [0, 0, 800, 32]
        run = [380, 8, 40, 16]
        frames = [[box, run, run.copy()], [box, run, run, run]]
        self.assertEqual(flow_root_node.compare(implied, frames)["status"], "passed")
        frames[0][-1][0] -= 1
        self.assertEqual(flow_root_node.compare(implied, frames)["status"], "failed")

    def test_frame_without_a_source_has_no_preferred_aspect_ratio(self):
        def doc(tag):
            leaf = dict(tag=tag, parent=1, text="")
            return SimpleNamespace(ahem=False, nodes=[dict(tag="p", parent=-1, text="caption"),
                dict(tag="div", parent=-1, text=""), leaf, leaf])

        heading = dict(wrapper=[{}, {}])
        panel = dict(height="80px")
        item = {"flex-grow": "1", "background-color": "rgb(0, 0, 255)"}
        ref = dict(panel, width="50%", float="left")
        ref["background-color"] = item["background-color"]
        case = flow_iframe_item.build(doc("iframe"), doc("div"),
            [heading, dict(panel, display="flex"), item, item], [heading, panel, ref, ref])
        self.assertEqual(case["expected"][0][2:4], [392, 80])
        self.assertEqual(protocol.request(case["boxes"][0]).count("svg_no_ratio 1"), 2)
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "doc.html"
            path.write_text('<!doctype html><style></style><iframe src="other"></iframe>', encoding="utf-8")
            with self.assertRaises(ValueError):
                flow_documents.Document(path, [])

    def test_identical_colors_do_not_mask_different_column_text_positions(self):
        case = dict(text=["word word", "ahem", 16], colors=[255, 255], control_colors=[255, 255])
        panel = [0, 0, 784, 32]
        frames = [[panel, [292, 0, 200, 32]], [[0, 0, 200, 32]]]
        self.assertEqual(flow_columns_item.compare(case, frames)["status"], "passed")
        frames[0][1][0] += .1
        result = flow_columns_item.compare(case, frames)
        self.assertEqual(result["differing_pixels"], 0)
        self.assertEqual(result["status"], "failed")
