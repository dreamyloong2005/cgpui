"""Geometry-only inline hosts. Never execute WPT code or inspect browser layout."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import boxes, geometry


class OffsetTest(unittest.TestCase):
    def extract(self, css="body { margin:0; padding:0; font-size:0 }",
                attrs="", count=2, extra=""):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "fixture.html"
            path.write_text(f"""<style>{css} .grid {{ display:inline-grid }}</style>
                <body {attrs} onload="checkLayout('.item')">{extra}""" +
                '<div class=grid><div class=item data-offset-x="12"></div></div>' * count)
            computed = [{"display": "inline-grid"}, {"selected": True}] * count
            with patch.object(geometry.cascade, "computed_styles", return_value=[computed]):
                return geometry.collect(path.parent, [path.name], object())[path.name]

    def test_siblings_share_native_row_and_keep_all_checks(self):
        case, = self.extract()
        self.assertEqual([c["index"] for c in case["checks"]], [2, 4])
        self.assertEqual([c["value"] for c in case["checks"]], [12, 12])
        self.assertIn("align-items:baseline", case["declarations"])
        native = "0 0 30 10 0 0 10 10 12 0 5 10 10 0 10 10 13 0 5 10:" + "0 " * 40
        result = geometry.compare_bounds(case, native)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["differences"][0]["actual"], 13)
        too_wide = native.replace("0 0 30 10", "0 0 900 10")
        self.assertEqual(geometry.compare_bounds(case, too_wide)["status"], "unsupported")

    def test_strut_contributes_no_width(self):
        case, = self.extract(css="body { margin:0; font:12px/1 Ahem; }", count=1)
        grid, strut = case["children"]
        self.assertEqual(grid["template"], "display:inline-grid")
        self.assertEqual(strut["width"], 0)
        self.assertEqual(strut["line_height"], 12)
        self.assertEqual(case["checks"][0]["index"], 2)

    def test_ambiguous_document_origin_stays_unsupported(self):
        for args in ({"css": "body {margin:5px; font-size:0}"},
                     {"attrs": 'style="padding:3px"'},
                     {"css": "body {margin:0;font-size:0} * { padding:2px }"},
                     {"css": "body {margin:0; font:12px/1 Ahem}"},
                     {"extra": "unknown text"}):
            with self.subTest(args=args):
                cases = self.extract(**args)
                self.assertTrue(cases)
                self.assertTrue(all(c["kind"] == "unsupported" for c in cases))

    def ahem(self, separator=" ", outer=None, inner=None):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "line.html"
            path.write_text(f"""<body onload="checkLayout('.grid')">
                <div data-expected-width=60 data-expected-height=34>
                <div class=grid data-offset-x=0></div>{separator}<div class=grid
                 data-offset-x=30 data-offset-y=6><div data-offset-x=5 data-offset-y=2></div>
                </div></div>""")
            wrapper = {"position": "relative", "width": "50px", "font-family": "Ahem",
                       "font-size": "10px", "line-height": "10px", "border-left-width": "5px",
                       "border-right-width": "5px", **(outer or {})}
            item = {"display": "inline-grid", "position": "relative", "width": "20px",
                    "selected": True, **(inner or {})}
            styles = [wrapper, item, dict(item, **{"border-top-width": "3px"}), {}]
            with patch.object(geometry.cascade, "computed_styles", return_value=[styles]):
                return geometry.collect(path.parent, [path.name], object())[path.name]

    def test_ahem_spaces_and_nested_offset_parent(self):
        case, = self.ahem(separator=" \n\t ")
        self.assertEqual(case["context"]["ahem_line"], 10)
        self.assertEqual(len(case["children"]), 2)
        self.assertEqual(len(case["checks"]), 7)
        native = "0 0 50 34 0 0 20 34 30 6.4 20 25 35 10.95 12 5:" + "0 " * 32
        self.assertEqual(geometry.compare_bounds(case, native)["status"], "passed")
        wrong = native.replace("35 10.95", "35 12")
        mismatch, = geometry.compare_bounds(case, wrong)["differences"]
        self.assertEqual((mismatch["relative_to"], mismatch["actual"]), (2, 3))

    def test_unmodeled_inline_formatting_contexts_stay_unsupported(self):
        for opts in ({"separator": ""}, {"separator": "\N{NO-BREAK SPACE}"},
                     {"outer": {"width": "49px"}}, {"outer": {"letter-spacing": "1px"}},
                     {"outer": {"font-family": "serif"}}, {"outer": {"line-height": "0px"}},
                     {"inner": {"vertical-align": "top"}}, {"inner": {"margin-right": "2px"}},
                     {"inner": {"writing-mode": "vertical-rl"}}, {"inner": {"width": "20%"}}):
            with self.subTest(opts=opts):
                cases = self.ahem(**opts)
                self.assertTrue(any(c["kind"] == "unsupported" for c in cases))
                self.assertFalse(any("ahem_line" in c.get("context", {}) for c in cases))

    def test_fixed_box_labels_only(self):
        grid = {"grid-auto-columns": "40px", "grid-auto-rows": "25px"}
        self.assertTrue(boxes.fixed_item_label("i1", {}, grid))
        del grid["grid-auto-rows"]
        grid["grid-template-rows"] = "50px"
        item = {"grid-row-start": "1"}
        self.assertTrue(boxes.fixed_item_label("i1", item, grid))
        self.assertFalse(boxes.fixed_item_label("i1", {}, grid))
        self.assertFalse(boxes.fixed_item_label("i1", {"grid-row-start": "2"}, grid))
        item["align-self"] = "baseline"
        self.assertFalse(boxes.fixed_item_label("i1", item, grid))
        item = {"width": "25px", "height": "10px", "justify-self": "end"}
        self.assertTrue(boxes.fixed_item_label("end", item, {}))
        self.assertFalse(boxes.fixed_item_label("end", item, {"align-items": "last baseline"}))

    def test_inline_grid_and_atomic_siblings_share_a_native_block_axis_baseline(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "inline.html"
            path.write_text("""<body onload="checkLayout('.wrapper')">
                <div class="wrapper"><div data-offset-x="34"></div>
                <div><div data-offset-x="15"></div></div>
                <div data-offset-x="34"></div></div>""")
            common = {"line-height": "0px", "writing-mode": "vertical-rl", "text-orientation": "sideways"}
            peer = dict(common, display="inline-block", width="18px", height="8px")
            styles = [dict(common, position="relative", selected=True), peer,
                      {**common, "display": "inline-grid", "grid-auto-flow": "column"},
                      {**common, "width": "34px", "height": "62px", "align-self": "baseline"}, peer]

            def read(rows):
                with patch.object(geometry.cascade, "computed_styles", return_value=[rows]):
                    return geometry.collect(path.parent, [path.name], object())[path.name]
            row, = read(styles)
            self.assertEqual([c["index"] for c in row["checks"]], [1, 3, 4])
            self.assertIn("align-items:baseline", row["declarations"])
            self.assertIn("writing-mode:vertical-rl", row["declarations"])
            grid = row["children"][1]
            self.assertIn("display:inline-grid", grid["template"])
            self.assertIn("align-self:baseline", grid["children"][0]["declarations"])
            for change in ({"height": "600px"}, {"vertical-align": "top"}, {"line-height": "3px"}):
                result = read([*styles[:-1], peer | change])
                self.assertTrue(any(c["kind"] == "unsupported" for c in result))


if __name__ == "__main__":
    unittest.main()
