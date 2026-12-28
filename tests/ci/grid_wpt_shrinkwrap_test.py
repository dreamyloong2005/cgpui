"""Container ratios and float auto widths must be measured independently of the match."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, ratio_frames, reftest, shrinkwrap

GRID = corpus.CACHE / "upstream" / corpus.GRID
P = dict(tag="p", parent=-1, text="Caption", attrs={}, line=1)
D = dict(P, tag="div", text="", line=2)
FILL = {"background-color": "rgb(0, 100, 0)"}
FRAME = FILL | {"width": "100px", "height": "100px"}
ROOT_GRID = {"display": "grid", "aspect-ratio": "2 / 1", "grid-template-columns": "repeat(auto-fill, 20px)"}


class ShrinkwrapTest(unittest.TestCase):
    def test_ratio_crosses_definite_wrapper_without_copying_match_sizes(self):
        nodes = [P, D, dict(D, parent=1), dict(D, parent=2)]
        outer = FRAME | {"width": "min-content", "height": "120px"}
        inner = {"height": "100%"}
        grid = ROOT_GRID | {"min-height": "60%"}
        def query(width, middle=inner):
            return ratio_frames.pair(nodes, [{}, outer, middle, grid], [P, D],
                                     [{}, FRAME | {"width": width}], "ref", None)
        a, b = query("80px"), query("90px")
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        self.assertNotEqual(a["expected_rectangles"], b["expected_rectangles"])
        self.assertEqual(a["property"], "shrink-block")
        self.assertEqual(a["context"]["height"], 120)
        host, leaf = a["children"]
        self.assertEqual(host["height_percent"], 100)
        self.assertEqual(leaf, {"min_height": 72, "declarations": "aspect-ratio:2 / 1"})
        for bad in ({}, {"height": "80%"}, inner | {"position": "relative"}):
            with self.assertRaises(ValueError):
                query("50px", bad)

    def test_content_box_not_border_box(self):
        grid = ROOT_GRID | FILL | {"width": "100px", "padding-top": "20px",
                                   "border-top-width": "10px", "border-top-style": "solid"}
        row = ratio_frames.pair([P, D, dict(D, parent=1)], [{}, grid, {}], [P, D],
                                [{}, FRAME], "ref", None)
        b = row["context"]
        self.assertNotIn("height", b)
        self.assertEqual((b["width"], b["padding_top"], b["border_top"]), (100, 20, 10))
        self.assertIn("aspect-ratio:2 / 1", b["declarations"])
        self.assertEqual(reftest.compare(row, "0 0 100 130 0 100 0")["differing_pixels"], 3000)
        for extra in ({"box-sizing": "border-box"}, {"float": "left"}, {"transform": "none"}):
            with self.assertRaises(ValueError):
                ratio_frames.pair([P, D], [{}, grid | extra], [P, D], [{}, FRAME], "ref", None)

    def test_text_preserves_breaks_rejects_visible_or_styled_runs(self):
        nodes = [dict(D, text="X\0XX"), dict(D, parent=0, tag="br")]
        font = {"font-family": "Ahem", "font-size": "11px", "line-height": "11px", "color": "rgba(0, 0, 0, 0)"}
        run, br = font | FILL, font | {"display": "inline"}
        box = shrinkwrap._text(nodes, [run, br], 0, 2)
        self.assertEqual([box["word_"+str(i)] for i in range(3)], [11, -2, 22])
        self.assertNotIn("glyph_r", box)
        for styles in ([run | {"color": "red"}, br], [run, br | {"clear": "left"}], [run, font]):
            with self.assertRaises(ValueError):
                shrinkwrap._text(nodes, styles, 0, 2)
        with self.assertRaises(ValueError):
            shrinkwrap._text(nodes, [run, br], 0, 1)

    def test_control_must_paint_on_both_sides(self):
        ink = dict(fill_r=1, fill_g=2, fill_b=3)
        float_box = dict(mt=2, ml=2, mr=2, stroke_r=1, stroke_g=2, stroke_b=3, children=[ink]*3)
        scene = dict(children=[float_box]*2)
        row = dict(scene, property="shrink-floats", reference_case=scene)
        paint = " ".join([f"{x} 2 10 1 1 2 3" for x in (2, 16) for _ in range(7)])
        self.assertEqual(reftest.compare(row, paint, [("ok", paint)])["status"], "passed")
        for bad in ("", " ".join(paint.split()[:49]), paint.replace("16 2", "2 2"), paint.replace("1 2 3", "0 0 0")):
            self.assertEqual(reftest.compare(row, bad, [("ok", bad)])["status"], "failed")

    def test_retained_width_requires_the_original_flush_and_target(self):
        head = '<p>Caption</p><div id="grid"><div></div><div></div></div>'
        code = 'document.body.offsetHeight; document.getElementById("grid").style.width = "90px";'
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"sample.html"
            def read(script, prefix=""):
                path.write_text(f"{prefix}{head}<script>{script}</script>")
                return ratio_frames.source(path, path.parent)
            self.assertEqual(read(code)["shrink_width"], 90)
            for bad in (code.replace("grid", "unknown"), code.split(";")[1]+";", code+"work();"):
                with self.assertRaises(ValueError):
                    read(bad)
            with self.assertRaises(ValueError):
                read(code, "<style>#grid {width: 12px !important}</style>")

    @unittest.skipUnless((GRID / ratio_frames.DYNAMIC).exists() and cascade.browser_path(),
                         "requires pinned WPT and Chromium")
    def test_eight_ordinary_documents_reach_the_native_harness(self):
        all_files = [p.relative_to(GRID).as_posix() for p in (GRID/"layout-algorithm").rglob("*shrinkwrap*.html")]
        all_files.extend(ratio_frames.RATIO)
        all_files.extend([ratio_frames.DYNAMIC, ratio_frames.DYNAMIC.replace(".html", "-ref.html")])
        names = [n for n in all_files if ratio_frames.matches(n)]
        results = reftest.collect(GRID, inventory.inventory(GRID, all_files), names, cascade.browser_path())
        self.assertEqual(len(results), 8)
        for name, rows in results.items():
            row, = rows
            self.assertEqual(row["kind"], "reftest", (name, row))
            if shrinkwrap.PATH.fullmatch(name):
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                left, control = row["children"]
                self.assertIn("20%", left["template"])
                self.assertIn("40px 20px 40px", control["template"])
                self.assertEqual(len(control["children"]), 3)
            if name == ratio_frames.DYNAMIC:
                ctx = row["context"]
                self.assertEqual((ctx["before"], ctx["after"]), (200, 150))
                self.assertNotIn("width", ctx)
