"""The layout-algorithm probes must preserve the original track and content inputs."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import algorithm_diagrams as diagrams, algorithm_prose as prose, algorithm_sources as sources
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / "layout-algorithm"
D = dict(tag="div", attrs={}, text="", parent=-1, line=1)


class AlgorithmTest(unittest.TestCase):
    def test_append_loop_is_bounded_and_keeps_original_siblings(self):
        html = """<html class="reftest-wait"><div id="x"><div></div></div>
        <div id="y"><div></div></div><script>
          var a = document.getElementById("x"); var b = document.getElementById("y");
          for (var i = 0; i < 5; ++i) {
            a.appendChild(document.createElement("div"));
            b.appendChild(document.createElement("div"));
          }
          document.documentElement.classList.remove('reftest-wait');</script></html>"""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"sample.html"
            def read(content):
                path.write_text(content)
                return sources.source(path, path.parent, dynamic=True)
            doc = read(html)
            self.assertEqual(doc["appended"], 5)
            self.assertEqual([n["parent"] for n in doc["nodes"]], [-1]+[0]*6+[-1]+[7]*6)
            for a, b in (("< 5", "< 2001"), ("++i", "--i"), ("b.append", "a.append"),
                         ('Id("x")', 'Id("y")'), ("</script>", "work();</script>")):
                with self.assertRaises(ValueError):
                    read(html.replace(a, b))

    def test_canvas_requires_the_flush_and_scripted_parent(self):
        html = """<div id="target"><div><canvas width=24 height=30></canvas></div></div>
          <script>document.body.offsetTop; document.getElementById('target').style.height = '80px';</script>"""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"sample.html"
            path.write_text(html)
            doc = sources.source(path, path.parent, dynamic=True)
            self.assertEqual(doc["height"], 80)
            self.assertEqual(doc["nodes"][-1]["image"]["image_width"], 24)
            for a, b in (("offsetTop", "noop"), ("'target'", "'other'"), ("height =", "width ="),
                         ("<script>", "<script src='extra.js'>")):
                path.write_text(html.replace(a, b))
                with self.assertRaises(ValueError):
                    sources.source(path, path.parent, dynamic=True)

    def test_only_constant_nonrepeating_gradients_have_a_solid_tile(self):
        root = {"display": "inline-grid", "position": "relative", "grid-template-columns": "0.5fr"}
        tile = {"width": "55px", "height": "35px", "selected": True}
        back = {"position": "absolute", "z-index": "-1", "background-color": "rgb(255, 0, 0)"}
        css = ".layer{width:55px;height:35px;background:linear-gradient(blue,blue) no-repeat;background-size:16px 11px;}"
        nodes = [D, dict(D, parent=0, attrs={"class": "layer"}), dict(D, parent=0)]
        def build(rule, color="rgb(0, 0, 255)"):
            layer = tile | {"background-image": f"linear-gradient(rgb(0, 0, 255), {color})"}
            return diagrams.single(dict(css=rule, nodes=nodes), [root, layer, back], 0)
        row = build(css)
        item = row["children"][0]
        self.assertEqual((item["width"], item["height"], item["tile_width"], item["tile_height"]), (55, 35, 16, 11))
        self.assertEqual(item["tile_b"], 255)
        for rule in (css.replace("no-repeat", "repeat"), css+".layer{background-position:center}", css.replace("16px", "50%")):
            with self.assertRaises(ValueError):
                build(rule)
        with self.assertRaises(ValueError):
            build(css, "rgb(0, 255, 0)")

    def test_prose_wrap_opportunities_and_auto_margins_are_preserved(self):
        s = {"margin-left": "auto", "margin-right": "auto", "margin-top": "12px"}
        n = dict(D, text="A long-term\nplan, worth 1,000.")
        para = prose._paragraph(n, s)
        self.assertEqual([w["word_space"] for w in para["children"]], [False, True, False, True, True, True])
        self.assertIn("margin-left:auto", para["declarations"])
        self.assertEqual(para["margin_top"], 12)
        for change in ({"white-space": "nowrap"}, {"margin-right": "1px"}, {"padding-left": "4px"}):
            with self.assertRaises(ValueError):
                prose._paragraph(n, s | change)

    def test_inline_block_content_and_transparent_text_are_not_removed(self):
        root = {"display": "inline-grid"}
        item = {"grid-column-end": "span 2", "min-width": "0px"}
        atom = {"selected": True, "display": "inline-block", "width": "60px", "height": "11px"}
        doc = dict(nodes=[D, dict(D, parent=0), dict(D, parent=1)])
        row = diagrams.single(doc, [root, item, atom], 0)
        self.assertEqual(row["children"][0]["inline_width"], 60)
        with self.assertRaises(ValueError):
            diagrams.single(doc, [root, item, atom | {"background-color": "rgb(0, 0, 0)"}], 0)
        doc = dict(nodes=[D, dict(D, text="XXX", parent=0)])
        text = {"color": "rgba(255, 0, 0, 0)", "font-family": "Ahem", "font-size": "10px", "line-height": "10px"}
        run = diagrams.single(doc, [root, text], 0)["children"][0]
        self.assertEqual(run["max_content"], 30)
        self.assertNotIn("glyph_r", run)
        with self.assertRaises(ValueError):
            diagrams.single(doc, [root, text | {"color": "rgba(255, 0, 0, 0.5)"}], 0)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_pinned_layout_algorithm_controls_reach_the_harness(self):
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in BASE.rglob("*.html")])
        names = [k for k, v in files.items() if v.get("single_match")]
        rows = reftest.collect(GRID, files, names, cascade.browser_path())
        special = [c for group in rows.values() for c in group if c["property"].startswith("algorithm-")]
        self.assertEqual(len(special), 9)
        for c in special:
            if c["property"] == "algorithm-append":
                self.assertEqual([len(item["children"]) for item in c["children"]], [974, 974])
            if c["property"] == "algorithm-prose":
                self.assertNotEqual(protocol.request(0, c), protocol.request(0, c["reference_case"]))
        for name in ("grid-item-margin-auto-columns-rows-vertical-rtl-001.html", "grid-track-ignores-max-size-001.html"):
            group = rows["layout-algorithm/"+name]
            self.assertTrue(all(row["kind"] == "reftest" and row["expected_rectangles"] for row in group))
