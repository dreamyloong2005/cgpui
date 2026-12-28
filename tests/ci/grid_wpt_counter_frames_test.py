"""Numbered diagrams must keep generated text, paint and actual getter results."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import counter_frames, protocol, reftest


def sheet(column):
    markup, styles = [], []
    font = {"font-size": "12px", "font-family": "monospace", "line-height": "12px"}

    def add(tag, parent, css, text=""):
        markup.append(dict(tag=tag, parent=parent, text=text, attrs={}, line=1))
        styles.append(font | css)
    for _ in range(2):
        i = len(markup)
        add("div", -1, dict(display="grid"))
        for _ in range(10):
            pseudo = dict(content="counter(i)", display="inline", width="auto", height="auto", align="baseline")
            add("i", i, {"grid-row-start": "1", "font-style": "italic", "::before": pseudo})
        add("div", i, {"display": "grid", "direction": "rtl", "grid-template-columns": "subgrid [a]"})
        add("x", i+11, {"direction": "rtl", "grid-column-start": column}, "x")
    css = "i {grid-row:1; counter-increment:i;} i::before {content:counter(i, decimal);}"
    return dict(nodes=markup, css=css), styles


class Numbered(unittest.TestCase):
    def setUp(self):
        self.source, self.styles = sheet("a")
        self.source["track_reads"] = [dict(index=i, property="grid-template-columns", expected="subgrid [a] []")
                                      for i in (11, 24)]

    def row(self):
        return counter_frames.request(self.source, self.styles, *sheet("1"), "match.html", True)

    def test_counter_scope_and_native_placement(self):
        row = self.row()
        self.assertTrue(row["context"]["read_columns"])
        for root in row["children"]:
            children = root["children"]
            self.assertTrue(children[0]["italic"])
            self.assertEqual(children[0]["text_char_0"], ord("1"))
            self.assertNotIn("text_char_1", children[0])
            self.assertEqual(children[9]["text_char_1"], ord("0"))
            probe, = children[-1]["children"]
            self.assertTrue(probe["rtl_word"])
            self.assertIn("grid-column-start:a", probe["declarations"])
            self.assertNotIn("width", probe)

    def test_reject_counter_changes_or_unpaired_read(self):
        self.source["css"] += "div{counter-reset:i}"
        with self.assertRaises(ValueError):
            self.row()
        self.source["css"] = sheet("a")[0]["css"]
        self.source["track_reads"].pop()
        with self.assertRaises(ValueError):
            self.row()

    def test_absolute_named_probe_needs_exactly_one_positioning_grid(self):
        def positioned():
            return counter_frames._sheet(self.source, self.styles, True)["children"][0]["children"][-1]

        for i in (0, 13):
            self.styles[i].update(position="relative")
            self.styles[i+12].update(position="absolute", left="0px", right="0px")
        child = positioned()
        self.assertTrue(child["static_grid_item"])
        probe, = child["children"]
        self.assertTrue(probe["absolute"])
        self.assertEqual(probe["declarations"], "grid-column-start:a")
        self.styles[11].update(position="relative")
        with self.assertRaises(ValueError):
            positioned()
        del self.styles[0]["position"]
        self.assertFalse(positioned()["static_grid_item"])
        del self.styles[11]["position"]
        with self.assertRaises(ValueError):
            positioned()

    def test_reference_block_hosts_only_an_absolute_marker(self):
        self.styles[0].update(position="relative")
        self.styles[11].update(width="54px")
        for key in ("display", "grid-template-columns"):
            del self.styles[11][key]
        with self.assertRaises(ValueError):
            self.row()
        self.styles[12].update(position="absolute", left="0px", right="0px")
        del self.source["track_reads"]
        host = self.row()["children"][0]["children"][-1]
        self.assertTrue(host["block_anchor"])
        self.assertNotIn("static_grid_item", host)
        self.source["nodes"][12]["text"] = "xx"
        with self.assertRaises(ValueError):
            self.row()

    def test_equality_is_not_sufficient_without_glyphs_or_getters(self):
        row = self.row()
        read = protocol.encode("subgrid [a] []")
        ref = "800 24 800 24::0 0 10 10 128 128 128"
        for values in ("", read, read+" "+read, read+" "+protocol.encode("subgrid [] []")):
            result = reftest.compare(row, ref.replace("::", ":"+values+":"), [("ok", ref)])
            self.assertEqual(result["status"], "failed")
