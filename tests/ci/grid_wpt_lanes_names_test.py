"""Line-name references exercise two separate native trees and the original getters."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_names as names, protocol, reftest_paint


def pair(**kw):
    nodes = [dict(parent=i-1, line=i+1, tag="div", text="x" if i == 3 else "", attrs={})
             for i in range(4)]
    styles = [{"display": "inline-grid-lanes", "grid-template-columns": "[a] 20px [b]", "fit-tolerance": "1px"},
              {"display": "grid", "grid-template-columns": "subgrid [first]"},
              {"display": "grid", "grid-template-columns": "subgrid [second]"},
              {"grid-column-start": "second", "background-color": "rgb(0, 128, 0)"}]
    ref = styles[:3]+[styles[3] | {"grid-column-start": "1"}]
    settings = dict(test=nodes, styles=styles, ref=nodes, css=ref, name="ref.html", flush=False,
                    wrapper=[{}, {}], other=[{}, {}])
    row, = names.requests(**(settings | kw))
    return row


class NamedLaneTests(unittest.TestCase):
    def test_solo_inline_uses_native_line_position_not_raw_ascent(self):
        font = {"font-size": "12px", "font-family": "monospace", "line-height": "12px"}
        wrapper = [font, font | {"margin-"+k: "0px" for k in ("top", "bottom", "left", "right")}]
        row = pair(flush=True, wrapper=wrapper, other=wrapper)
        for request in (row, row["reference_case"]):
            self.assertEqual(request["context"]["solo_strut"], 12)
        ink = " : 0 0 20 40 0 128 0 G 78 1 1 1 1 1 0 0 0 ff"
        refs = [("ok", "20 40 18 0 40"+ink)]
        compare = lambda head: reftest_paint.compare(row, head+ink, refs)
        self.assertEqual(compare("20 40 13 0 40")["status"], "passed")
        for head in ("20 40 8 1 41", "20 40 38 0 41", "20 40 18", "20 40 18 nan 40"):
            self.assertEqual(compare(head)["status"], "failed")
        self.assertNotIn("solo_strut", pair()["context"])

    def test_shared_grid_zero_advance_is_native(self):
        nodes = [dict(parent=i-1, line=i+1, tag="item" if i else "grid-lanes",
                      text="1" if i else "", attrs={"style": "width:2ch"} if i else {})
                 for i in range(2)]
        styles = [{"display": "inline-grid-lanes", "grid-template-columns": "auto"}, {"width": "14px"}]
        row = names._single(nodes, styles, False)
        self.assertTrue(row["context"]["lane_native_ch"])
        self.assertFalse(row["context"]["ch_mono"])
        self.assertEqual(row["children"][0]["lane_ch_width"], 2)
        self.assertNotIn("width", row["children"][0])
        with self.assertRaises(ValueError):
            names._single(nodes, styles[:1] + [{"width": "10px", "box-sizing": "border-box"}], False)

    def test_rtl_overflow_is_compared_outside_panel(self):
        nodes = [dict(parent=i-1, line=i+1, tag="div", text="", attrs={}) for i in range(2)]
        css = [{"display": "grid-lanes", "grid-template-columns": "[a] 10px", "width": "10px"},
               {"grid-column-start": "a"}]
        ref = [css[0], {"grid-column-start": "1"}]
        row = pair(test=nodes, ref=nodes, styles=css, css=ref)
        self.assertEqual(row["reference_case"]["panel_offset"], {"shift_x": 8})
        value = "10 10 10 : -1 0 11 10 255 0 0"
        refs = [("ok", value)]
        self.assertEqual(reftest_paint.compare(row, value, refs)["status"], "passed")
        clipped = value.replace("-1 0 11", "0 0 10")
        self.assertEqual(reftest_paint.compare(row, clipped, refs)["status"], "failed")

    def test_counter_tokens_cannot_be_ignored(self):
        source = {"nodes": [], "css": "i {counter-increment:i;} i::before {content:counter(i);}"}
        with self.assertRaises(ValueError):
            names.lanes_named_panels.prepare("x/column-subgrid-abs-pos-001.html", source, [])

    def test_live_root_keeps_authored_names_and_local_templates(self):
        row = pair()
        self.assertIn("display:inline-grid-lanes", row["declarations"])
        self.assertIn("fit-tolerance:1px", row["declarations"])
        self.assertTrue(row["context"]["lane_tree"])
        self.assertNotIn("ordinary_grid_root", row["context"])
        children = list(protocol.flatten(row["children"]))
        self.assertIn("subgrid [second]", children[1]["template"])
        self.assertEqual(children[2]["declarations"], "grid-column-start:second")
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))

    def test_read_chain_is_independent_of_expected_literals(self):
        reads = [dict(index=i+1, expected="subgrid ["+s+"] []", property="grid-template-columns")
                 for i, s in enumerate(("first", "second"))]
        row = pair(reads=reads)
        self.assertEqual(row["property"], "track-frame")
        self.assertTrue(row["context"]["read_chain"])
        self.assertNotIn("read_chain", row["reference_case"]["context"])
        altered = pair(reads=[reads[0], reads[1] | {"expected": "wrong"}])
        self.assertEqual(protocol.request(0, row), protocol.request(0, altered))
        ink = "0 0 20 10 0 128 0 G 78 1 1 1 1 1 0 0 0 ff"
        reply = "20 10 8:" + "/".join(protocol.encode(r["expected"]) for r in reads) + ":" + ink
        refs = [("ok", "20 10 8 : "+ink)]
        self.assertEqual(reftest_paint.compare(row, reply, refs)["status"], "passed")
        self.assertEqual(reftest_paint.compare(altered, reply, refs)["status"], "failed")
        for value in (reply.replace("20 10 8", "20 10 9"), reply.replace("128", "129"), reply[:-2]+"aa",
                      reply.replace("/"+protocol.encode(reads[-1]["expected"]), "")):
            self.assertEqual(reftest_paint.compare(row, value, refs)["status"], "failed")
        for bad in ([], [reads[1]], [reads[0], reads[0]], [reads[0] | {"index": 5}]):
            with self.assertRaises(ValueError):
                pair(reads=bad)

    def test_different_hosts_and_style_omissions_fail_closed(self):
        with self.assertRaises(ValueError):
            pair(other=[{}, names.FLEX])
        with self.assertRaises(ValueError):
            pair(wrapper=[{}, names.FLEX], other=[{}, names.FLEX])
        first = [{"wrapper": [{}, names.FLEX]}]
        names.shell(first)
        self.assertEqual(first[0]["wrapper"], [{}, {}])
        second = [{"wrapper": [{}, names.FLEX | {"flex-wrap": "wrap"}]}]
        names.shell(second)
        self.assertIn("flex-wrap", second[0]["wrapper"][1])
        with self.assertRaises(ValueError):
            pair(styles=[])
        row = pair()
        self.assertEqual(reftest_paint.compare(row, "", [])["status"], "failed")
