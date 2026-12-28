"""Contained tracks retain every overflow shape and independent reference style."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_contained_panels as panels, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
DIR = GRID / "grid-lanes/intrinsic-sizing"
FILL = {"background-color": "rgb(1, 2, 3)"}
TRACE = ("45 12 | 0 0 45 12 1 2 3 1 4 0 -1 -1 -1"
         " | 0 0 20 10 1 2 3 0.5 0 0 -1 -1 -1 | 0 15 20 10 1 2 3 0.5 0 0 -1 -1 -1")


def fixture(lanes):
    root = dict(tag="div", parent=-1, text="", attrs={}, line=1)
    style = FILL | {"display": "grid-lanes" if lanes else "grid", "contain": "size", "width": "max-content",
                    "contain-intrinsic-width": "45px", "contain-intrinsic-height": "12px",
                    "grid-template-rows": "10px 10px", "row-gap": "5px", "border-radius": "4px"}
    child = FILL | {"width": "20px", "height": "10px", "opacity": "0.5"}
    return [root, dict(root, parent=0), dict(root, parent=0)], [style, child, dict(child)]


class ContainmentFramesTest(unittest.TestCase):
    def test_opacity_radius_and_overflow_are_part_of_the_comparison(self):
        query, = panels.requests(*fixture(True), *fixture(False), "ref")
        def compare(a, b):
            return reftest.compare(query, a, [("ok", b)])["status"]
        self.assertEqual(compare(TRACE, TRACE), "passed")
        for bad in (TRACE.rsplit(" | ", 1)[0], TRACE.replace("0.5", "1"), TRACE.replace("1 4", "1 0"),
                    TRACE.replace("15", "nan"), TRACE.replace("45 12 |", "46 12 |")):
            with self.subTest(trace=bad):
                self.assertEqual(compare(bad, bad), "failed")
        self.assertEqual(compare(TRACE.replace("15", "15.000001"), TRACE), "failed")
        self.assertEqual(compare(TRACE, TRACE.replace("10", "9")), "failed")

    def test_absent_override_differs_from_explicit_zero(self):
        def empty(lanes, explicit):
            nodes, css = fixture(lanes)
            if explicit:
                css[0]["contain-intrinsic-height"] = "0px"
            else:
                del css[0]["contain-intrinsic-height"]
            return nodes[:1], css[:1]
        for explicit in (True, False):
            query, = panels.requests(*empty(True, explicit), *empty(False, explicit), "ref")
            self.assertEqual("inner_height" in query["context"], explicit)
            outcome = reftest.compare(query, "45 0", [("ok", "45 0")])
            self.assertEqual(outcome["status"], "passed" if explicit else "failed")
            self.assertEqual(reftest.compare(query, "0 0", [("ok", "0 0")])["status"], "failed")

    def test_independent_contained_css_and_paired_block_flow(self):
        query, = panels.requests(*fixture(True), *fixture(False), "ref")
        ref = fixture(False)
        ref[1][0]["grid-template-rows"] = "30px 30px"
        other, = panels.requests(*fixture(True), *ref, "ref")
        self.assertEqual(protocol.request(0, query), protocol.request(0, other))
        self.assertNotEqual(protocol.request(0, query["reference_case"]),
                            protocol.request(0, other["reference_case"]))
        for i, change in ((0, {"position": "absolute"}), (0, {"margin-bottom": "2px"}),
                          (1, {"height": "40%"}), (1, {"opacity": "0.7"})):
            ref = fixture(False)
            ref[1][i].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                panels.requests(*fixture(True), *ref, "ref")

    def test_orthogonal_panel_uses_measured_height_for_sibling(self):
        p = dict(tag="p", parent=-1, text="Caption", attrs={}, line=1)
        div = dict(p, tag="div", text="")
        root = FILL | {"writing-mode": "vertical-lr", "display": "grid-lanes", "contain": "size",
                       "contain-intrinsic-width": "20px", "contain-intrinsic-height": "10px"}
        paint = FILL | {"width": "20px", "height": "10px"}
        query, = panels.requests([p, div, div], [{}, root, paint], [p, div], [{}, dict(paint, height="20px")], "ref")
        frame = "20 10 | 0 0 20 10 1 2 3 1 0 0 -1 -1 -1"
        self.assertEqual(reftest.compare(query, frame)["status"], "passed")
        self.assertEqual(reftest.compare(query, frame.replace("10", "9"))["differing_pixels"], 20)

    @unittest.skipUnless(DIR.is_dir() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_real_pairs_and_number_of_frames(self):
        names = [p.relative_to(GRID).as_posix() for p in DIR.glob("*.html")
                 if panels.PATH.fullmatch(p.relative_to(GRID).as_posix())]
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in DIR.glob("*.html")])
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(results), 12)
        self.assertEqual(sum(map(len, results.values())), 16)
        for name, entries in results.items():
            for c in entries:
                with self.subTest(name=name):
                    self.assertEqual(c["kind"], "reftest", c)
                    self.assertEqual(c["property"], "contained-panel")
                    if "reference_case" in c:
                        self.assertNotEqual(protocol.request(0, c), protocol.request(0, c["reference_case"]))


if __name__ == "__main__":
    unittest.main()
