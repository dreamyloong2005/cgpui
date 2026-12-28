"""Containment, overflow, and ordinary versus lanes subgrid assignment."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import formatting_context, reftest


class FormattingContext(unittest.TestCase):
    def check_panel(self, kind, parent="inline-grid", nested="grid"):
        nodes = [dict(tag="div", line=2, text="", attrs={}, parent=i) for i in (-1, 0, 1)]
        outer = {"display": parent, "position": "relative", "width": "80px",
                 "vertical-align": "top", "grid-template-rows": "0px 60px"}
        child = {"display": nested, "grid-template-rows": "subgrid", "width": "80px", "height": "60px",
                 "grid-row-start": "1", "grid-row-end": "3", "background-color": "rgb(200, 0, 0)"}
        leaf = {"grid-row-start": "1", "background-color": "rgb(0, 128, 0)"}
        if nested == "grid-lanes":
            leaf["width"] = "100%"
        target = {"display": "inline-block", "vertical-align": "top", "width": "80px",
                  "height": "60px", "background-color": "rgb(0, 128, 0)"}
        row, = formatting_context.requests(nodes, [outer, child | kind, leaf], nodes[:1], [target],
                                            "ref", True, "lanes" in parent+nested)
        return row

    def test_declarations_survive_to_native_layout(self):
        for parent in ("inline-grid", "inline-grid-lanes"):
            for child in ("grid", "grid-lanes"):
                for key, value in (("contain", "layout"), ("container-type", "inline-size")):
                    row = self.check_panel({key: value}, parent, child)
                    item, = row["children"]
                    self.assertIn(f"{key}:{value}", item["template"])
                    self.assertIn("grid-template-rows:subgrid", item["template"])
                    self.assertEqual(item["children"][0]["declarations"], "grid-row-start:1")
                    self.assertEqual(row["context"]["child_lanes"], child == "grid-lanes")
                    self.assertEqual(row["context"]["outer_lanes"], parent == "inline-grid-lanes")

    def test_geometry_and_opaque_reference_required(self):
        row = self.check_panel({"contain": "paint"})
        self.assertEqual(reftest.compare(row, "80 60 0 : 0 0 80 60 0 128 0")["status"], "passed")
        for paint in ("81 60 0 : 0 0 80 60 0 128 0", "80 60 0 : 0 0 80 60 200 0 0"):
            self.assertEqual(reftest.compare(row, paint)["status"], "failed")
        with self.assertRaises(ValueError):
            self.check_panel({"filter": "blur(1px)"})

    def test_hidden_clip_requires_both_flags(self):
        style = {"display": "grid", "overflow-x": "hidden", "overflow-y": "hidden"}
        box = dict(template="grid-template-rows:subgrid", hidden=True, scrollable_x=True)
        self.assertEqual(formatting_context.overflow_style(style, box, False), style)
        box["scrollable_y"] = True
        self.assertEqual(formatting_context.overflow_style(style, box, False), {"display": "grid"})
