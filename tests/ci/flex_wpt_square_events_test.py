"""Dynamic reftests must retain the original tree, flushes and anonymous runs."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import square_boxes, square_events, square_mutations, protocol


class EventTests(unittest.TestCase):
    def test_last_text_becomes_a_native_anonymous_item_before_removal(self):
        nodes = [dict(tag="div", text="foo bar", offsets=[0], parent=-1, attrs={"id": "flex"},
                      default_family="Arial"), dict(tag="div", text="", parent=0, attrs={})]
        script = "function go(){flex.getBoundingClientRect();flex.removeChild(flex.lastChild);}"
        initial, final = square_events.removal(script, nodes)
        self.assertEqual(nodes[0]["text"], "foo bar")
        styles = [dict(display="flex", width="100px"), dict(width="100px", height="100px")]
        before, _ = square_boxes.build(0, dict(nodes=initial), styles, {})
        boxes, _ = square_boxes.build(0, dict(nodes=final), styles, {})
        self.assertEqual(len(before[0]["children"]), 2)
        self.assertEqual(len(boxes[0]["children"]), 1)
        command, = protocol.requests(dict(kind="square", before=before, boxes=boxes))
        self.assertTrue(command.startswith("relayout "))
        self.assertEqual(command.count("text_anonymous 1"), 1)
        self.assertIn("text_char_3 32", command)
        with self.assertRaises(ValueError):
            square_events.removal(script + "go();", nodes)

    def test_adjacent_space_survives_text_node_removal(self):
        nodes = [dict(tag="div", text="", offsets=[0], parent=-1, attrs={"id": "flex"})]
        script = """function go(){let whitespace=document.createTextNode("   ");
          let text=document.createTextNode("x y");flex.appendChild(whitespace);flex.appendChild(text);
          flex.offsetHeight;text.remove();}"""
        before, after = square_events.removal(script, nodes)
        self.assertEqual(before[0]["removed_run"], "   x y")
        self.assertEqual(after[0]["text"], "   ")
        with self.assertRaises(ValueError):
            square_events.removal(script.replace('"   "', '"abc"'), nodes)

    def test_positioned_mutation_keeps_three_layouts(self):
        nodes = [dict(attrs={"id": name}) for name in ("a", "b", "c")]
        original = deepcopy(nodes)
        script = """var flex=document.getElementById("a");flex.offsetWidth;
                    var it2=document.getElementById("b");it2.style.width="60px";flex.offsetWidth;
                    flex.style.top="4px";var child=document.getElementById("c");
                    child.style.top="1px";flex.offsetWidth;"""
        first, middle, last = square_mutations.snapshots(script, nodes)
        self.assertEqual(first, original)
        self.assertNotIn("style_changes", middle[0])
        self.assertEqual(middle[1]["style_changes"], [("width", "60px")])
        self.assertEqual(last[2]["style_changes"], [("top", "1px")])
        with self.assertRaises(ValueError):
            square_mutations.snapshots(script + "ignored();", nodes)
