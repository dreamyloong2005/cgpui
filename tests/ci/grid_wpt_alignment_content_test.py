"""Strict alignment panel and caption guards, including native host boundaries."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import alignment_content as content, alignment_exports as exports, alignment_root
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest, subgrid_panels

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / "alignment"
D = dict(tag="div", parent=-1, line=1, attrs={}, text="")


class AlignmentContentTest(unittest.TestCase):
    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_stretch_empty_controls_and_independent_references(self):
        paths = [p.name for p in GRID.glob("stretch-grid-item-*.html")]
        names = [n for n in paths if not n.endswith("-ref.html")]
        tests = reftest.collect(GRID, inventory.inventory(GRID, paths), names, cascade.browser_path())
        self.assertEqual(len(tests), 4)
        for name, rows in tests.items():
            toggle = not name.endswith("-overflow.html")
            self.assertEqual(len(rows), 1 if toggle else 20, name)
            for i, panel in enumerate(rows):
                self.assertEqual(panel["kind"], "reftest", (name, panel.get("reason")))
                other = panel["reference_case"]
                self.assertNotEqual(protocol.request(0, panel), protocol.request(0, other))
                item, = panel["children"]
                ref, = other["children"]
                self.assertNotIn("width", item)
                if toggle:
                    self.assertTrue(item["radio" if "radio" in name else "checkbox"])
                    self.assertFalse(other["declarations"])
                    self.assertEqual([ref["width"], ref["height"]], [50, 50])
                else:
                    self.assertTrue(panel["compare_baseline"])
                    self.assertNotIn("min_width", item)
                    self.assertIn("min_width", ref)
                    self.assertEqual(item.get("margin_left", 0), 7 if i % 10 >= 5 else 0)
                    self.assertIn("grid-column-start:2", item["declarations"])
                    if "button" in name:
                        self.assertEqual(item.get("scrollable_x", False), i % 5 < 3)
                    else:
                        self.assertFalse(item["scrollable_x"])
                        self.assertIn("justify-self:start", ref["declarations"])
                        self.assertEqual("align-self:start" in ref["declarations"], i % 10 >= 5)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_inline_end_margin_and_percentage_scroll_frames(self):
        names = ["firefox-bug-1881495.html", "grid-child-percent-basis-resize-1.html"]
        files = inventory.inventory(GRID, names+[n.replace(".html", "-ref.html") for n in names])
        tests = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(tests[names[0]]), 6)
        for index, row in enumerate(tests[names[0]]):
            item, = row["children"]
            self.assertEqual(item["inline_end_margin"], -1)
            self.assertEqual(item["max_content"], 89)
            self.assertEqual(item["word_1"], 30)
            self.assertEqual(item["vertical"], index >= 3)
            self.assertEqual(row["reference_case"]["children"][0]["max_content"], 90)
        scroll, = tests[names[1]]
        self.assertEqual(scroll["children"][0]["max_height"], 100)
        self.assertEqual(scroll["children"][1]["height_percent"], 100)
        self.assertNotIn("height", scroll["context"])
        self.assertEqual(len(scroll["reference_case"]["children"]), 21)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_empty_item_baselines_with_horizontal_marker_and_orthogonal_grids(self):
        paths = [p.name for p in GRID.glob("grid-container-baseline-synthesized-*.html")]
        names = ["reference/grid-container-baseline-synthesized-001-ref.html", *paths]
        files = inventory.inventory(GRID, names)
        self.assertEqual(len(paths), 4)
        tests = reftest.collect(GRID, files, paths, cascade.browser_path())
        for name, groups in tests.items():
            self.assertEqual(len(groups), 5, (name, groups[0].get("reason")))
            for panel in groups:
                marker, block, nested, flex, table = panel["children"]
                self.assertEqual(marker["word_0"], 20)
                self.assertIn("grid-template-rows:60px", block["template"])
                self.assertIn("template", nested["children"][0])
                self.assertTrue(flex["children"][0]["empty_flex"])
                self.assertTrue(table["children"][0]["fixed_table"])
                self.assertEqual(len(panel["expected_rectangles"]), 21)

    def test_line_control_requires_a_single_in_flow_baseline(self):
        root = {"position": "relative", "width": "80px", "height": "65px", "padding-bottom": "30px",
                "border-top-style": "solid", "border-top-width": "5px", "border-top-color": "rgb(0, 0, 0)"}
        fixed = {"position": "absolute", "left": "40px", "top": "20px"}
        line = {"padding-top": "10px"}
        nodes = [D, dict(D, text="X", parent=0), dict(D, text="X", parent=0)]
        frame, ink = exports._control(nodes, [root, fixed, line], 20)
        self.assertEqual(frame, [80, 100, 31])
        self.assertEqual(ink[-1][:4], [40, 25, 20, 20])
        for a, b in ((fixed, fixed), (line, line), (fixed, line | {"height": "0px"})):
            with self.assertRaises(ValueError):
                exports._control(nodes, [root, a, b], 20)

    def test_line_source_uses_computed_inline_host_and_rejects_unknown_values(self):
        text = {"font-family": "Ahem", "font-size": "20px", "line-height": "20px"}
        nodes = [dict(D, text="XX", offsets=[1]), dict(D, parent=0), dict(D, parent=1),
                 dict(D, parent=2), dict(D, parent=2, text="X")]
        for source in ("auto", "first", "last", "unknown"):
            host = text | {"display": "inline-block", "baseline-source": source}
            css = [text, host, text, text, text]
            if source == "unknown":
                with self.assertRaises(ValueError):
                    exports._line(nodes, css)
            else:
                self.assertEqual(exports._line(nodes, css)[-1], source != "first")
        flex = text | {"display": "inline-flex", "baseline-source": "last"}
        with self.assertRaises(ValueError):
            exports._line(nodes + [dict(D, parent=1, text="X")], [text, flex, text, text, text, text])

    @unittest.skipUnless(cascade.browser_path(), "requires Chromium")
    def test_baseline_source_cascade_and_missing_engine_support(self):
        host = dict(D, attrs={"style": "baseline-source:last"})
        sheet = "div{--source:first;baseline-source:var(--source)!important}"
        docs = [dict(css=css, nodes=[host], selector="*") for css in ("", sheet)]
        browser = cascade.browser_path()
        styles = cascade.computed_styles(docs, browser)
        self.assertEqual([s[0]["baseline-source"] for s in styles], ["last", "first"])
        with patch.object(cascade, "SCRIPT", "CSS.supports=()=>false;\n" + cascade.SCRIPT):
            styles = cascade.computed_styles(docs, browser)
        for style, in styles:
            self.assertTrue(style["unsupported-baseline-source"])

    def test_gradient_must_be_an_unclipped_nonrepeating_flat_tile(self):
        color = "rgb(0, 128, 0)"
        root = {"width": "80px", "height": "60px", "background-image": f"linear-gradient({color}, {color})",
                "margin-top": "-5px", "margin-left": "-4px"}
        sheet = ".a{background:linear-gradient(green, green) no-repeat 6px 10px / 40px 20px;}.b{background-color:red}"
        def render(css):
            return alignment_root._gradient(dict(css=css, nodes=[D]), root.copy())
        shift, ink = render(sheet)
        self.assertEqual(shift, dict(shift_x=-4, shift_y=-5))
        self.assertEqual(ink, [[2, 5, 40, 20, 0, 128, 0]])
        for a, b in (("40px", "100px"), ("no-repeat", "repeat"), ("10px", "10%")):
            with self.assertRaises(ValueError):
                render(sheet.replace(a, b))

    def test_cycle_comparison_keeps_content_alignment_and_percentage(self):
        nodes = [D, dict(D, text="X", parent=0), dict(D, text="X", parent=0)]
        text = {"font-family": "Ahem", "font-size": "20px", "line-height": "20px"}
        grid = {"display": "inline-grid", "height": "100px", "grid-template-columns": "repeat(2, auto)"}
        cyclic = text | {"height": "20%", "align-content": "baseline"}
        row, _ = content._cycle(nodes, [grid, text, cyclic])
        self.assertEqual(row["children"][-1]["height_percent"], 20)
        self.assertIn("align-content:baseline", row["children"][-1]["declarations"])
        with self.assertRaises(ValueError):
            content._cycle(nodes, [grid, text, cyclic | {"align-content": "end"}])

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_pinned_pairs_preserve_authored_baseline_and_ratio_inputs(self):
        paths = [p.relative_to(GRID).as_posix() for p in BASE.rglob("*.html")]
        files = inventory.inventory(GRID, [*paths, "reference/grid-inline-baseline-ref.html"])
        slider = "alignment/grid-self-alignment-stretch-input-range.html"
        names = [p for p, f in files.items() if f.get("single_match") and
                 (content.PATH.fullmatch(p) or subgrid_panels.PATH.fullmatch(p) or p == slider)]
        rows = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertGreaterEqual(len(names), 17)
        for p in names:
            self.assertTrue(rows[p])
            for case in rows[p]:
                self.assertEqual(case["kind"], "reftest", (p, case.get("reason")))
                if "reference_case" in case:
                    self.assertNotEqual(protocol.request(0, case), protocol.request(0, case["reference_case"]))
                else:
                    self.assertTrue(case["expected_rectangles"])
        ratio, = rows["alignment/grid-content-distribution-029.html"]
        self.assertEqual(ratio["underlying"], "aspect-ratio:2 / 1")
        self.assertEqual(ratio["context"]["max_width"], 50)
        panels = rows["alignment/grid-container-baseline-item-without-baseline-001.html"]
        self.assertEqual([p["context"].get("last_line", False) for p in panels], [True, False, False, False])
        self.assertIn("last_line 1", protocol.request(0, panels[0]))
        first, = rows["alignment/grid-container-baseline-inline-block-first-001.html"]
        self.assertNotIn("last_line", first["context"])
        canvas, = rows["alignment/self-baseline/grid-self-baseline-008.html"]
        self.assertTrue(canvas["children"][-1]["canvas_lines"])
        self.assertEqual(len(canvas["children"][-1]["children"]), 2)
        for axis, first in (("align", [86, 102]), ("justify", [102, 86])):
            panels = rows[f"alignment/grid-baseline-{axis}-001.html"]
            self.assertEqual([r["expected_frame"] for r in panels], [first]*4)
            self.assertTrue(panels[0]["children"][0]["ahem_descender"])
            self.assertEqual(panels[0]["children"][0]["word_1"], -2)
            self.assertEqual(panels[0]["children"][0]["stroke_r"], 0)
            self.assertNotIn("glyph_r", panels[0]["children"][-1])
            self.assertIn(axis+"-self:baseline", panels[1]["children"][-1]["declarations"])
            self.assertIn("align-content:baseline", panels[2]["children"][0]["declarations"])
            self.assertNotIn("stroke_r", panels[3]["children"][0])
            self.assertIn("stroke_r", panels[3]["children"][-1])
        sideways, = rows["alignment/grid-inline-baseline.html"]
        self.assertTrue(sideways["children"][0]["vertical"])
        self.assertTrue(sideways["reference_case"]["context"]["inline_block"])
        self.assertIn("text-orientation:sideways", sideways["declarations"])
        self.assertEqual(len(rows["alignment/grid-baseline-002.html"]), 7)
        scroll = rows["alignment/grid-baseline-003.html"]
        self.assertEqual([s["expected_frame"][-1] for s in scroll], [114, 90])
        self.assertTrue(scroll[1]["children"][0]["scrollable_y"])
        gutters, = rows["alignment/grid-gutters-014.html"]
        self.assertIn("column-gap:10%", gutters["declarations"])
        self.assertNotIn("width", gutters["context"])
        self.assertEqual(gutters["expected_frame"], [220, 120])
        self.assertTrue(gutters["children"][-1]["absolute"])
        self.assertEqual(len(rows[slider]), 8)
        for k, panel in enumerate(rows[slider]):
            leaf, = panel["children"]
            control, = panel["reference_case"]["children"]
            self.assertTrue(leaf["range_input"])
            self.assertEqual(leaf["range_plain"], k >= 4)
            self.assertNotIn("width", leaf)
            self.assertEqual(control["width"], 0 if k % 2 else 300)
            self.assertEqual("justify-self:normal" in leaf["declarations"], k % 4 >= 2)
