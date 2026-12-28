"""Grid Lanes baseline probes require independent trees, advances and native ink."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest
from grid_wpt_support import lanes_baseline_flex as flex, lanes_baseline_ink as ink, lanes_baseline_panels as panels
from grid_wpt_support import lanes_baseline_query as query
from grid_wpt_support import lanes_baseline_writing as writing

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / "grid-lanes/baseline"
DIV = dict(tag="div", line=1, parent=-1, attrs={}, text="")
LABEL = dict(kind="reftest", property="lane-baseline",
             children=[dict(paint_label=True, text_char_0=65)])
PAIR = dict(LABEL, context={"width": 10}, reference_case=dict(LABEL, context={"width": 11}))
GLYPH = "G 41 1 0 0 1 1 0 0 0 ff"


class GridLanesBaselineTest(unittest.TestCase):
    def test_sideways_turns_both_dimensions_and_requires_unclipped_ink(self):
        tile = {"font-family": "monospace", "width": "80px", "min-height": "30px"}
        for mode, turns in (("sideways-lr", -1), ("sideways-rl", 1)):
            style = tile | {"writing-mode": mode}
            physical = writing._project(style, mode)
            self.assertEqual((physical["height"], physical["min-width"]), ("80px", "30px"))
            with self.assertRaises(ValueError):
                writing._project(style | {"padding-left": "1px"}, mode)
            row = dict(PAIR, orthogonal=mode, half_line=20, reference_case=dict(PAIR["reference_case"], orthogonal=mode))
            result = writing.compare(row, [10, 20], GLYPH, GLYPH)
            self.assertEqual((result["status"], result["quarter_turns"], result["frame"]), ("passed", turns, [20, 10]))
            for frame, value in (([10, 21], GLYPH), ([10, 20], GLYPH+" 9 0 2 5 0 0 0")):
                with self.assertRaises(ValueError):
                    writing.compare(row, frame, value, value)
            with self.assertRaises(ValueError):
                writing.compare(dict(row, orthogonal="vertical-lr"), [10, 20], GLYPH, GLYPH)

    def test_query_grammar_requires_initial_flush_target_and_only_one_color_change(self):
        html = """<html class="reftest-wait"><style>#g {display: grid-lanes}
          @container (min-width: 143px) { #leaf {background: blue;} }</style><body>
          <div id="box"><div id="g"><div id="fixed"></div><div id="item"><div id="size">
          <div id="leaf"></div></div></div></div></div><script>
          document.body.offsetTop; document.getElementById("box").style.width = "fit-content";
          document.documentElement.classList.remove("reftest-wait");</script></body></html>"""
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)/"example.html"
            path.write_text(html)
            source = query.source(path, path.parent)
            self.assertEqual(source["baseline_query"], 143)
            self.assertNotIn("@container", source["css"])
            self.assertEqual(source["nodes"][-1]["attrs"], {"style": "background-color:blue"})
            for a, b in (("offsetTop", "unknown"), ("#leaf", "#size"), ("blue;", "blue; width: 2px"),
                         ('"box").style', '"item").style'), ("fit-content", "max-content"),
                         ("</script>", "work();</script>"), ("grid-lanes", "grid-lanes!important")):
                path.write_text(html.replace(a, b))
                with self.assertRaises(ValueError):
                    query.source(path, path.parent)

    def test_caption_and_hard_break_are_paired_before_native_layout(self):
        doc = dict(nodes=[dict(DIV, tag="pre", text="Caption"), DIV,
                          dict(DIV, parent=1, text="A\0B"), dict(DIV, parent=2, tag="br")])
        font = {"font-family": "monospace"}
        styles = [{}, {"display": "grid-lanes"}, font, font | {"display": "inline"}]
        ref = [{}, {"display": "grid"}, *styles[2:]]
        row, = panels.requests(doc, styles, doc, ref, "other")
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
        self.assertEqual(row["children"][0]["break_after"], 1)
        for index, extra in ((0, {"text": "Other"}), (2, {"text": "AB"}), (3, {"parent": 1})):
            nodes = list(doc["nodes"])
            nodes[index] = nodes[index] | extra
            with self.assertRaises(ValueError):
                panels.requests(doc, styles, dict(nodes=nodes), ref, "other")
        with self.assertRaises(ValueError):
            panels.requests(doc, styles, doc, [*ref[:3], ref[-1] | {"font-size": "12px"}], "other")

    def test_columns_require_indivisible_items_and_no_unmodelled_offsets(self):
        nodes = [DIV, dict(DIV, parent=0, attrs={"class": "piece"})]
        rule = ".piece { break-inside: avoid; }"
        columns = {"column-count": "2", "column-gap": "4px", "column-width": "20px"}
        def host(css, extra):
            return flex._reference(dict(nodes=nodes, css=css), [columns | extra, {}], 0, 2, False, False)
        self.assertEqual(host(rule, {})["column_width"], 20)
        for invalid in ("", rule.replace("piece", "other"), rule*2):
            with self.assertRaises(ValueError):
                host(invalid, {})
        for extra in ({"margin-top": "10px"}, {"position": "relative"}, {"width": "10px"}):
            with self.assertRaises(ValueError):
                host(rule, extra)

    def test_native_advance_missing_mask_and_changed_ink_must_fail(self):
        source = "10 10 : " + GLYPH
        def result(target):
            return reftest.compare(PAIR, source, [("ok", target)])["status"]
        self.assertEqual(result(source), "passed")
        for target in (source.replace("10 10", "10 11"), "nan 10 : "+GLYPH, "10 10 : ",
                       source[:-2], source[:-2]+"fe", source.replace("41", "42"), "10 10 : 0 0 1 1 0 0 0"):
            self.assertEqual(result(target), "failed")

    def test_half_pixel_baseline_edges_are_measured_not_rounded_or_skipped(self):
        row = dict(kind="reftest", property="lane-baseline", context={"width": 10}, children=[])
        row = dict(row, reference_case=dict(row, context={"width": 11}))
        solid = "10 10 : 0 0 4 4 0 0 0"
        half = "10 10 : 0 0 4.5 4 0 0 0"
        for a, b in [(solid, half), (half, solid)]:
            result = reftest.compare(row, a, [("ok", b)])
            self.assertEqual(result["status"], "failed")
            self.assertEqual(result["comparison_scale"], 2)
            self.assertEqual(result["differing_pixels"], 8)
            self.assertEqual(result["first_difference"]["x"], 8)
        self.assertEqual(reftest.compare(row, half, [("ok", half)])["status"], "passed")
        for bad in ("10 10 : 0 0 4.5 4 0 0 256", "10 10 : 0 0 4.5 4 255 255 255"):
            self.assertEqual(reftest.compare(row, bad, [("ok", bad)])["status"], "failed")

    def test_subpixel_proof_only_commutes_disjoint_operations(self):
        disjoint, overlap = "2.5 0 1 1 0 0 255", "0 0 1 1 0 0 255"
        def swapped(solid):
            return ink.exact(PAIR, GLYPH+" "+solid, solid+" "+GLYPH)["status"]
        self.assertEqual(swapped(disjoint), "passed")
        self.assertEqual(swapped(overlap), "failed")
        self.assertEqual(ink.exact(PAIR, GLYPH, GLYPH[:-2]+"fe")["status"], "failed")
        for bad in (GLYPH[:-2]+"00", GLYPH[:-2], GLYPH+" 0 0 1 1 0 0 256",
                    GLYPH.replace("0 0 1 1", "900 0 1 1"), GLYPH.replace("0 0 0 ff", "255 255 255 ff")):
            with self.assertRaises(ValueError):
                ink.exact(PAIR, bad, bad)
        with self.assertRaises(ValueError):
            ink.exact(dict(PAIR, reference_case=PAIR), GLYPH, GLYPH)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_real_container_and_item_controls_reach_the_native_harness(self):
        sources = [p.relative_to(GRID).as_posix() for p in BASE.glob("*.html")]
        files = inventory.inventory(GRID, sources)
        tests = [k for k, v in files.items() if v.get("single_match")]
        results = reftest.collect(GRID, files, tests, cascade.browser_path())
        condition, = [v[0] for v in results.values() if v and v[0].get("property") == "lane-baseline-query"]
        self.assertEqual(condition["context"]["threshold"], 150)
        self.assertEqual(reftest.compare(condition, "0 0 100 100 0 128 0")["status"], "passed")
        self.assertEqual(reftest.compare(condition, "0 0 100 100 255 0 0")["status"], "failed")
        pairs = {k: v for k, v in results.items() if v and all(r.get("property") == "lane-baseline" for r in v)}
        self.assertGreaterEqual(len(pairs), 34)
        self.assertGreaterEqual(sum(map(len, pairs.values())), 70)
        self.assertEqual({r["orthogonal"] for v in pairs.values() for r in v if "orthogonal" in r}, writing.MODES)
        for name, rows in pairs.items():
            for i, row in enumerate(rows):
                self.assertEqual(row["panel_index"], i)
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]), name)
                self.assertIn("grid-lanes", row["declarations"])
                self.assertNotIn("grid-lanes", row["reference_case"]["declarations"])
