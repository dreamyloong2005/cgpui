"""Keep document and Grid/Flex intrinsic contexts under native layout."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.geometry import cases
from flex_wpt_support.geometry_boxes import native_box
from flex_wpt_support.geometry_table import table_inputs
from flex_wpt_geometry_mutations_test import read


class FlexDocument(unittest.TestCase):
    def test_quirks_is_explicit_and_passed_to_nested_items(self):
        page = """<div id=root><div><div data-expected-height=80></div></div></div>
          <script>checkLayout('#root')</script>"""
        for prefix, quirks in (("<!doctype html>", False), ("<!doctype quirks>", True), ("", True)):
            source, = read(prefix + page)
            row, = cases("quirks", source, [dict(display="flex", selected=True), {}, dict(height="50%")])
            item = row["boxes"][0]["children"][0]
            self.assertEqual(item.get("quirks", False), quirks)
            self.assertEqual(item["children"][0]["height_percent"], 50)

    def test_shared_grid_container_and_flex_item_css(self):
        style = {"display": "grid", "grid-template-rows": "30px", "flex-grow": "2", "flex-basis": "10%"}
        box = native_box(dict(tag="div", text=""), style, {"display": "flex"}, False)
        self.assertEqual(set(box["style"].split(";")),
                         {"display:grid", "flex-grow:2", "flex-basis:10%", "grid-template-rows:30px"})
        child = native_box(dict(tag="div", text=""), dict(display="flex"),
                           {"display": "grid", "native-grid-root": True}, False)
        self.assertTrue(child["grid_item"] and child["flex"])

    def test_disjoint_section_calls_preserve_each_test_target(self):
        page = """<!doctype html><section id=a><div class=t data-expected-width=1></div></section>
          <section id=b><div data-expected-width=2></div></section><script>
          checkLayout('#a .t'); checkLayout('#b');</script>"""
        source, = read(page)
        self.assertEqual(source["selector"], "#a .t,#b")
        styles = [{}, dict(display="flex", selected=True), dict(selected=True), dict(display="flex")]
        rows = cases("sections", source, styles)
        self.assertEqual([row["expected"][0]["value"] for row in rows], [1, 2])
        with self.assertRaisesRegex(ValueError, "overlapping"):
            read(page.replace("'#b'", "'#a'"))
        with self.assertRaisesRegex(ValueError, "no subject"):
            read(page.replace("#a .t", "#a .missing"))

    def test_only_empty_fixed_layout_table_is_supported(self):
        node = dict(tag="table", attrs={"style": "table-layout:fixed"}, text="")
        box = {}
        self.assertTrue(table_inputs(box, node, "table"))
        self.assertEqual(box, dict(table_fixed=True, table_role=1, table_spacing=2))
        with self.assertRaisesRegex(ValueError, "fixed table"):
            table_inputs({}, dict(node, offsets=[0]), "table")
