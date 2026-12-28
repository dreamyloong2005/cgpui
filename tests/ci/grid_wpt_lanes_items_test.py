"""Single-axis testharness extraction; expected values stay off the native wire."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_items, programs, protocol, sizing_probes

TRACKS = """
<style>#grid-lanes {display:grid-lanes;width:60px;height:70px}
#item::before {content:"";display:block;width:105px;height:85px}</style>
<div id="grid-lanes"><div id="item"></div></div>
<script src="../../grid-definition/support/testing-utils.js"></script>
<script>
const item = document.getElementById("item");
let testset = "unlabeled";
function checkTrackSizes(span, trackList, expected) {
  item.style.gridRow = `span ${span}`;
  TestingUtils.testGridTemplateRows("grid-lanes", trackList, expected, testset);
}
checkTrackSizes(1, "auto", "85px");
item.style.minHeight = "45px";
checkTrackSizes(2, "0fr auto", "45px 25px");
</script>"""
SIZES = """
<style>#grid-lanes {display:grid-lanes;grid-template-columns:auto;width:50px;height:50px}
#content {width:125px;height:75px}
.min {min-width:calc(100% + 15px)}</style>
<div id="grid-lanes"><div id="item"><div id="content"></div></div></div>
<script>
"use strict";
const cs = getComputedStyle(document.getElementById("grid-lanes"));
const item = document.getElementById("item");
function check(name, size) {
  item.className = name;
  test(function() {
    assert_equals(cs.gridTemplateColumns, size + "px", "grid-template-columns");
  }, name + " - columns");
}
check("min", 50);
check("auto", 125);
</script>"""


class LanesItemsTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name) / "css/css-grid"
        self.helper = self.grid / "grid-definition/support/testing-utils.js"
        self.helper.parent.mkdir(parents=True)
        self.helper.write_bytes(b"/* inert stand-in */")
        pin = patch.object(lanes_items, "HELPER", sha256(self.helper.read_bytes()).hexdigest())
        pin.start()
        self.addCleanup(pin.stop)

    def translate(self, page, stem="row-flex-track-intrinsic-sizes"):
        name = "grid-lanes/items/" + stem + ".html"
        path = self.grid / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(page.encode())
        return programs.extract(path, name, {"type": "testharness"})

    def test_one_axis_only_with_the_full_assignment_history(self):
        first, last = self.translate(TRACKS)
        self.assertEqual([c["kind"] for c in (first, last)], ["assigned", "assigned"])
        self.assertEqual(last["property"], "grid-template-rows")
        self.assertIn("display:grid-lanes", last["declarations"])
        self.assertEqual(last["to"].split("\x1e"), ["grid-template-rows:auto", "grid-template-rows:0fr auto"])
        self.assertEqual(last["context"], dict(grid_profile=1, lane_items=1, width=60, height=70, lane_rows=True))
        self.assertEqual(last["children"][0], dict(declarations="grid-row:span 2", min_content=105,
                                                   max_content=105, line_height=85, min_height=45))
        self.assertNotIn("min_height", first["children"][0])
        newer = self.translate(TRACKS.replace("45px 25px", "20px 50px"))[-1]
        self.assertEqual(protocol.request(0, last), protocol.request(0, newer))

    def test_automatic_minimum_uses_the_stylesheet_and_ahem(self):
        css = self.grid.parent / "support/grid.css"
        css.parent.mkdir()
        css.write_text(".constrainedContainer {width:10px;height:10px}", encoding="utf8")
        item, = self.translate("""
          <link rel="stylesheet" href="/css/support/grid.css">
          <link rel="stylesheet" href="/fonts/ahem.css">
          <style>.grid-lanes {display:grid-lanes;grid-template-columns:auto;font:10px/1 Ahem}
                 .item {padding:0px 5px; min-width:12px}</style>
          <div class="constrainedContainer">
            <div id="a" class="grid-lanes"><div class="item">XX XXX</div></div>
          </div>
          <script>function testGridColumnsValues(id, computedColumnValue) {
            assert_equals(window.getComputedStyle(document.getElementById(id))
                .getPropertyValue('grid-template-columns'), computedColumnValue); }
          setup({explicit_done:true}); document.fonts.ready.then(()=>{
            test(()=>{ testGridColumnsValues("a", "22px"); }, "minimum"); done(); });</script>""",
                               "column-automatic-minimum-for-auto")
        self.assertEqual(item["context"]["available_width"], 10)
        child, = item["children"]
        self.assertEqual((child["min_width"], child["min_content"], child["max_content"]), (22, 30, 60))

    def test_class_changes_are_independent_snapshots(self):
        first, last = self.translate(SIZES, "column-minimum-contribution-with-percentages")
        self.assertEqual([c["layout_phase"] for c in (first, last)], [1, 2])
        self.assertEqual(first["layout_replay"], "inert-snapshot")
        self.assertEqual(first["children"][0]["declarations"], "min-width:calc(100% + 15px)")
        self.assertEqual(last["children"][0]["declarations"], ";")
        self.assertEqual(first["children"][0]["max_content"], 125)
        self.assertFalse(first["context"]["lane_rows"])

    def test_two_floats_have_distinct_native_geometry_and_track_checks(self):
        source = """<style>.container{width:200px}
          .item::before,.item::after {float:left;width:35px;height:35px}</style>
          <script>const minContent = 35; const maxContent = 70;
          for (const percentage of [0, 100]) {assert_equals(a, b)}</script>"""
        with patch.dict(sizing_probes.DIGESTS, {sizing_probes.LANE_FIT: sha256(source.encode()).hexdigest()}):
            cases = self.translate(source, "column-fit-content-percentage")
        self.assertEqual(len(cases), 16)
        self.assertEqual([q["kind"] for q in cases[:2]], ["geometry", "resolved"])
        self.assertTrue(cases[0]["context"]["lane_fit"])
        self.assertIn("display:inline grid-lanes", cases[0]["declarations"])
        self.assertEqual(cases[0]["children"][0]["word_1"], 35)
        self.assertIn("min_width", cases[0]["children"][0])
        self.assertNotIn("min_width", cases[-1]["children"][0])

    def test_bad_grammars_fail_closed(self):
        for page in (TRACKS.replace("gridRow", "gridColumn"), TRACKS.replace("testGridTemplateRows",
                     "testGridTemplateColumns"), TRACKS.replace("grid-lanes;", "grid;"),
                     TRACKS + "<script>noop()</script>", TRACKS.replace('"auto"', 'getValue()')):
            with self.subTest(page=page):
                self.assertEqual(self.translate(page)[0]["kind"], "unsupported")
        self.helper.write_bytes(b"changed")
        self.assertEqual(self.translate(TRACKS)[0]["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
