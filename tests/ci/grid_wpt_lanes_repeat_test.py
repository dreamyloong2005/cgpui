"""Repeat sizing uses authored constraints, not reference sizes or cached geometry."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_repeat as repeat, lanes_repeat_panels as panels
from grid_wpt_support import lanes_repeat_scroll as scroll, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
DIR = GRID / repeat.BASE
INK = {"background-color": "rgb(0, 90, 0)"}
FIXED = {"width": "100px", "height": "100px"}
P = dict(tag="p", text="Caption", attrs={}, line=1, parent=-1)
D = dict(P, tag="div", text="", line=2)


def resized(width="100px"):
    root = INK | {"display": "inline-grid-lanes", "min-width": "60%", "height": "100px",
                  "grid-template-columns": "repeat(auto-fill, 50px)"}
    return repeat.request([P, D, dict(D, parent=1)], [{}, FIXED | {"width": "0px"}, root],
                          [P, D], [{}, INK | FIXED | {"width": width}], "ref", ("width", "100px"))


def panel(lanes):
    style = INK | {"display": "inline-grid-lanes" if lanes else "inline-grid", "vertical-align": "top",
                   "grid-template-columns": "[a] repeat(auto-fill, [b] 20px)", "width": "60px"}
    item = INK | {"width": "100%", "height": "8px", "grid-column-start": "-3 b"}
    for side in ("top", "right", "bottom", "left"):
        style["border-"+side+"-width"] = "1px"
        style["border-"+side+"-style"] = "solid"
    return [dict(D, space_before=True), dict(D, parent=0)], [style, item]


class RepeatTest(unittest.TestCase):
    def test_minimum_retains_both_bases_and_reference_is_independent(self):
        a, b = resized(), resized("90px")
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        ctx = a["context"]
        self.assertNotIn("width", ctx)
        self.assertEqual((ctx["initial_basis"], ctx["basis"], ctx["min_width_percent"]), (0, 100, 60))
        raw = "0 0 50 100 0 90 0 | 0 0 100 100 0 90 0"
        self.assertEqual(reftest.compare(a, raw)["status"], "passed")
        self.assertEqual(reftest.compare(b, raw)["differing_pixels"], 1000)
        for bad in (raw.split(" | ")[1], raw.replace("50", "nan"), raw.replace("50", "bad"),
                    raw.replace("90", "80"), raw.replace("100 100", "50 100")):
            self.assertEqual(reftest.compare(a, bad)["status"], "failed")

    def test_preferred_ratio_and_hidden_item_stay_native(self):
        root = INK | {"display": "inline-grid-lanes", "aspect-ratio": "2 / 1", "min-height": "35px",
                      "grid-template-columns": "repeat(auto-fill, auto)"}
        leaf = {"width": "40px", "height": "2px", "visibility": "hidden"}
        tree = [P, D, dict(D, text="x", parent=1)]
        query = repeat.request(tree, [{}, root, leaf], [P, D], [{}, FIXED | INK], "ref", None)
        self.assertEqual(query["to"], "aspect-ratio:2 / 1")
        self.assertEqual(query["context"]["min_height"], 35)
        self.assertNotIn("min_width", query["context"])
        self.assertEqual(query["children"], [dict(width=40, height=2)])
        del leaf["visibility"]
        with self.assertRaises(ValueError):
            repeat.request(tree, [{}, root, leaf], [P, D], [{}, FIXED | INK], "ref", None)

    def test_requires_exact_resize_and_scroll_programs(self):
        base = """<!DOCTYPE html><style>.grid-lanes {display: inline-grid-lanes;}</style>
        <p>Caption</p><div id="target" style="height:100px;width:0px"></div><script>{}</script>"""
        first = "document.body.offsetTop; document.getElementById('target').style.width = '100px';"
        second = "window.scrollTo(0, document.body.scrollHeight);"
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "sample.html"
            for module, program in ((repeat, first), (scroll, second)):
                path.write_text(base.replace("{}", program))
                result = module.source(path, path.parent)
                self.assertTrue(result.get("repeat_change") or result.get("repeat_scroll"))
                for change in (program + "evil();", program.replace("document.body.", ""), first+second):
                    path.write_text(base.replace("{}", change))
                    with self.assertRaises(ValueError):
                        module.source(path, path.parent)

    def test_named_lines_and_inline_gaps_cannot_disappear(self):
        query, = panels.requests(*panel(True), *panel(False), "ref")
        self.assertIn("-3 b", query["children"][0]["declarations"])
        self.assertTrue(query["context"]["lane_flow"])
        self.assertNotIn("grid_profile", query["reference_case"]["context"])
        baseline = panel(False)
        baseline[0][0]["space_before"] = False
        with self.assertRaises(ValueError):
            panels.requests(*panel(True), *baseline, "ref")
        for bad in ("", "62 10 : 0 0 62 10 0 90 0"):
            self.assertEqual(reftest.compare(query, bad, [("ok", bad)])["status"], "failed")

    def test_scroll_must_move_ink_with_the_viewport(self):
        query = dict(context=dict(width=300, height=810, fill_r=0, fill_g=90, fill_b=0, body_margin=8))
        trace = "226 | 8 -218 300 810 0 90 0"
        self.assertEqual(scroll._scroll(query, trace)[0], 226)
        for bad in (trace.replace("-218", "0"), trace.replace("226", "0"), trace.replace("810", "600")):
            with self.assertRaises(ValueError):
                scroll._scroll(query, bad)

    @unittest.skipUnless(DIR.is_dir() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_all_repeat_resize_named_line_and_held_panels_reach_native(self):
        names = [p.relative_to(GRID).as_posix() for p in DIR.rglob("*.html")]
        files = inventory.inventory(GRID, names)
        selected = [n for n in names if repeat.PATH.fullmatch(n) or panels.PATH.fullmatch(n)
                    or scroll.PATH.fullmatch(n) and files[n].get("single_match")
                    and "window.scrollTo" in (GRID/n).read_text(encoding="utf8")]
        result = reftest.collect(GRID, files, selected, cascade.browser_path())
        self.assertEqual(len(result), 18)
        for n in selected:
            for row in result[n]:
                self.assertEqual(row["kind"], "reftest", (n, row))
                if "reference_case" in row:
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
        self.assertEqual(sum(map(len, result.values())), 106)


if __name__ == "__main__":
    unittest.main()
