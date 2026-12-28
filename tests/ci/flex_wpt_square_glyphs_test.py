"""Ahem geometry and color must come from the live native tree."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import protocol, square_boxes, square_paint, square_mutations, evaluate

SCRIPT = """window.onload=()=>{flex.offsetLeft; flex.classList.add("active")
    document.documentElement.classList.remove("reftest-wait")}"""
CSS = {"display": "flex", "font-family": "Ahem", "font-size": "20px", "line-height": "20px",
       "color": "rgb(255, 0, 0)"}


class GlyphTests(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", text="X", attrs={"id": "flex"}, parent=-1)]

    def test_anonymous_color_changes_on_the_same_tree(self):
        before, after = square_mutations.snapshots(SCRIPT, self.nodes, True)
        self.assertNotIn("class", before[0]["attrs"])
        self.assertEqual(after[0]["attrs"]["class"], "active")
        start, _ = square_boxes.build(0, dict(nodes=before), [CSS], {})
        end, layers = square_boxes.build(0, dict(nodes=after), [dict(CSS, color="rgb(0, 128, 0)")], {})
        case = dict(kind="square", boxes=end, before=start, layers=layers, expected=[[0, 0, 20, 20, 32768]])
        square_paint.prepare(case)
        command, = protocol.requests(case)
        self.assertTrue(command.startswith("paint relayout 1 "))
        self.assertIn("run_ink 16711680", command)
        self.assertIn("run_ink 32768", command)
        other = deepcopy(case)
        other["expected"][0][4] = 1
        self.assertEqual(protocol.requests(other), [command])
        self.assertEqual(evaluate.compare(case, [("ok", "100 20 1 0 0 20 20 32768 0")])["status"], "passed")
        with self.assertRaises(ValueError):
            square_paint.decode(layers[0]["ink"], "100 20 1 0 0 20 20 16711680 0")

    def test_reject_extra_script_or_missing_glyphs(self):
        with self.assertRaises(ValueError):
            square_mutations.snapshots(SCRIPT.replace("flex.offsetLeft;", "foo();"), self.nodes, True)
        self.nodes[0].update(text="", offsets=[0])
        self.nodes.append(dict(tag="div", parent=0, attrs={}, text="XXX"))
        style = dict(CSS, **{"word-break": "break-all"})
        child = dict(style, display="block", **{"padding-right": "calc(-50% + 100px)"})
        boxes, layers = square_boxes.build(0, dict(nodes=self.nodes), [style, child], {})
        leaf = boxes[0]["children"][0]
        self.assertEqual(leaf["min_content"], 20)
        self.assertEqual(leaf["max_content"], 60)
        self.assertEqual(leaf["padding_percent_right"], -50)
        with self.assertRaises(ValueError):
            square_paint.decode(layers[0]["ink"], "60 20 0")
