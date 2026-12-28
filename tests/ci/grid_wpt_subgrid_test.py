"""Reject ambiguous or lossy projections of subgrid sizing and writing-mode fixtures."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest
from grid_wpt_support import subgrid_orthogonal as ortho, subgrid_panels as panels, subgrid_templates as templates
from grid_wpt_support import glyph_paint, subgrid_baselines as baselines, subgrid_cards as cards

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / "subgrid"
D = dict(tag="div", parent=-1, line=1, attrs={}, text="")


class SubgridTest(unittest.TestCase):
    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_grid_in_lane_controls_and_shared_axis_probes(self):
        prefix = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
        paths = [p.relative_to(GRID).as_posix() for p in (GRID / prefix).rglob("*.html")
                 if "/alignment/" in p.as_posix() or "-orthogonal-writing-mode-" in p.name or "-button" in p.name]
        files = inventory.inventory(GRID, [*paths, "subgrid/orthogonal-writing-mode-005-ref.html"])
        names = [p for p, f in files.items() if f.get("single_match")]
        self.assertEqual(len(names), 16)
        tests = reftest.collect(GRID, files, names, cascade.browser_path())
        for name, rows in tests.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", (name, row.get("reason")))
                self.assertEqual(row["context"]["grid_profile"], 1)
                if "reference_case" in row:
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
            if name.endswith("-button.html"):
                self.assertEqual(rows[0]["context"]["button_columns"], "column-" in name)
                self.assertTrue(rows[0]["children"][0]["children"][-1]["rtl_word"])
            if name.endswith("-axis-001.html"):
                self.assertEqual(len(rows), 4)
                self.assertIn("self:baseline", rows[-1]["children"][0]["declarations"])
            if name.endswith("-axis-002.html"):
                self.assertEqual(len(rows[0]["children"]), 32)
                self.assertIn("inline-grid-lanes", rows[0]["reference_case"]["declarations"])
            if name.endswith("stretch-001.html"):
                self.assertEqual(len(rows), 8)
                self.assertIn("writing-mode:vertical-rl", rows[4]["children"][0]["template"])
            if "-orthogonal-writing-mode-004" in name:
                self.assertEqual(len(rows), 20)
                self.assertIn("repeat(auto-fill,", rows[0]["children"][0]["template"])
            if name.endswith("column-subgrid-orthogonal-writing-mode-001.html"):
                def first_text(row):
                    return row["children"][0]["children"][0]["children"][0]
                actual, control = first_text(rows[0]), first_text(rows[0]["reference_case"])
                self.assertNotIn("break_after", actual)
                self.assertEqual(control["break_after"], 1)
                self.assertEqual(actual["first_indent"], control["first_indent"])

    def test_anonymous_text_inherits_only_text_and_does_not_replace_parent(self):
        leaf = dict(D, parent=0, text="First second")
        font = {"font-family": "monospace", "line-height": "16px"}
        grid = font | {"display": "grid"}
        child = grid | {"grid-template-rows": "subgrid", "margin-left": "5px", "grid-column-start": "2"}
        nodes = [dict(D, tag="article"), leaf]
        row = panels._article(nodes[:], [grid, child], True)
        item, = row["children"]
        text, = item["children"]
        self.assertEqual(item["margin_left"], 5)
        self.assertIn("subgrid", item["template"])
        self.assertIn("grid-column-start:2", item["declarations"])
        self.assertEqual(text["declarations"], "")
        self.assertNotIn("margin_left", text)
        self.assertTrue(text["paint_label"])
        self.assertEqual(leaf["text"], "First second")
        with self.assertRaises(ValueError):
            panels._article([dict(nodes[0], text="extra"), leaf], [grid, child], True)

    def test_nonpainting_atoms_use_each_inline_advance(self):
        nodes = [D, dict(D, parent=0), dict(D, parent=1), dict(D, parent=2), dict(D, parent=2)]
        grid = {"display": "grid"}
        zero = {"font-size": "0px", "selected": True}
        atom = zero | {"display": "inline-block", "width": "30px", "height": "15px"}
        css = [grid, grid | {"grid-template-rows": "subgrid"}, zero, atom]
        ref = {"width": "30px", "height": "30px", "background-color": "rgb(0, 128, 0)"}
        def build(end):
            return panels._run(nodes, [*css, atom | end], [D], [ref], "ref", False)
        leaf = build({"width": "20px"})["children"][0]["children"][0]
        self.assertEqual((leaf["min_content"], leaf["max_content"], leaf["space_width"]), (30, 50, 0))
        self.assertEqual((leaf["word_0"], leaf["word_1"]), (30, 20))
        for edit in ({"height": "1px"}, {"padding-left": "4px"}, {"background-color": "rgb(0, 0, 0)"}):
            with self.assertRaises(ValueError):
                build(edit)

    def test_hidden_leaf_still_sizes_the_comparison_grid(self):
        css = [{"padding-top": "5px"}, {"display": "grid", "height": "200px"},
               {"visibility": "hidden", "background-color": "rgb(0, 0, 0)", "height": "25px"}]
        nodes = [D, dict(D, parent=0), dict(D, parent=1)]
        host, grid, item = panels._wrapped(nodes, css)
        self.assertEqual(host["grid-template-columns"], "100%")
        self.assertEqual(grid, css[1])
        self.assertEqual(item, {"height": "25px"})
        self.assertIn("visibility", css[2])
        with self.assertRaises(ValueError):
            panels._wrapped(nodes, [*css[:2], css[2] | {"border-left-width": "3px"}])

    def test_ahem_runs_keep_indent_and_accent_advance(self):
        font = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px"}
        run = ortho._run("A B", font, 7)
        self.assertEqual((run["first_indent"], run["min_content"], run["max_content"]), (7, 17, 37))
        run = ortho._run("ÉÉ", font | {"writing-mode": "vertical-rl"}, 0)
        self.assertEqual((run["word_0"], run["ahem_accent"], run["vertical_rl"]), (20, 2, True))
        for text in ("ÉA", "A É", "A!"):
            with self.assertRaises(ValueError):
                ortho._run(text, font, 0)

    def test_hidden_suffix_affects_wrapping_but_not_ink(self):
        nodes = [dict(D, text="one", offsets=[3]), dict(D, parent=0, tag="span", text=" two")]
        font = {"font-family": "monospace", "line-height": "16px"}
        span = font | {"display": "inline", "visibility": "hidden"}
        run = cards._text(nodes, [font, span], 0, [[1], []])
        self.assertEqual(run["text_char_6"], ord("o"))
        self.assertEqual(run["visible_words"], 1)
        self.assertEqual(glyph_paint._words(dict(children=[run])), {b"one": 1})
        for edit in ({"visibility": "visible"}, {"font-size": "10px"}, {"display": "block"}):
            with self.assertRaises(ValueError):
                cards._text(nodes, [font, span | edit], 0, [[1], []])
        with self.assertRaises(ValueError):
            glyph_paint._words(dict(children=[run | {"visible_words": 3}]))

    def test_baseline_paint_checks_both_underline_and_fifth_em_offsets(self):
        frame = ("40 20 9 : 0 0 40 1 0 0 0 0 1 1 18 0 0 0 39 1 1 18 0 0 0 0 19 40 1 0 0 0 "
                 "1 9 10 1 0 0 255 12 9 20 1 0 0 255 1 4.2 4 4 0 0 0")
        golden = [("ok", frame)]
        self.assertEqual(baselines.compare(frame, golden)["status"], "passed")
        for a, b in (("4.2", "4.4"), ("12 9", "13 9"), ("0 0 255", "0 0 254")):
            self.assertEqual(baselines.compare(frame.replace(a, b), golden)["status"], "failed")
        with self.assertRaises(ValueError):
            baselines._decoration(dict(nodes=[D], css=".x { text-decoration: underline red; }"))

    @unittest.skipUnless(BASE.exists(), "requires pinned WPT")
    def test_template_matrix_interprets_only_the_literal_clone_loop(self):
        sample = BASE / "alignment-in-subgridded-axes-002.html"
        html = sample.read_text(encoding="utf-8")
        doc = templates.source(sample, GRID)
        nodes = doc["nodes"]
        self.assertEqual(len(nodes), 1+3*32)
        self.assertEqual(nodes[3]["attrs"]["class"], "item as js")
        self.assertEqual(nodes[14]["attrs"]["class"], "subgrid vlr")
        self.assertEqual(nodes[-1]["attrs"]["class"], "item ab jb")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"matrix.html"
            for a, b in (("cloneNode(true)", "cloneNode(false)"), ("* 2", "* 3"),
                         ("</script>", "evil();</script>"), ('id="wrapper"', 'id="other"')):
                path.write_text(html.replace(a, b), encoding="utf-8")
                with self.assertRaises(ValueError):
                    templates.source(path, path.parent)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_native_subgrid_pairs_keep_distinct_test_and_reference_inputs(self):
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in BASE.rglob("*.html")])
        names = [k for k, v in files.items() if v.get("single_match") and (
            panels.PATH.fullmatch(k) or k.endswith("orthogonal-writing-mode-006.html") or
            k.endswith("alignment-in-subgridded-axes-002.html") or "writing-directions-" in k or
            k.endswith(("subgrid-button.html", "subgrid-item-block-size-001.html")))]
        result = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertGreaterEqual(len(names), 20)
        button, = result["subgrid/subgrid-button.html"]
        self.assertTrue(button["context"]["button_columns"])
        self.assertEqual(button["children"][0]["children"][1]["text_char_0"], ord(","))
        self.assertTrue(button["children"][0]["children"][2]["rtl_word"])
        for name in names:
            self.assertTrue(result[name], name)
            for row in result[name]:
                self.assertEqual(row["kind"], "reftest", (name, row.get("reason")))
                if "reference_case" in row:
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]), name)
                else:
                    self.assertTrue(row["expected_rectangles"], name)
