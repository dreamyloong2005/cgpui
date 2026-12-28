"""Native Grid Lanes probes must preserve each authored CSSOM assertion."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import cascade, evaluate, inventory, lanes_getters, lanes_harness, protocol
from grid_wpt_support.corpus import CACHE

FOLDER = "grid-lanes/track-sizing/auto-repeat/"
BASE = CACHE / "upstream/css/css-grid"
HEAD = """<script src="/resources/testharness.js"></script>
<script src="/resources/testharnessreport.js"></script>"""
FIXED = HEAD + """
<style>.lanes {display:grid-lanes;grid-template-rows:repeat(auto-fit, 30px);height:120px}
       .lanes > div {height:100%;width:20px}</style>
<div class="lanes"><div style="grid-row:2"></div><div></div></div>
<script>
test(function() {
  const container = document.querySelector(".lanes");
  const computedStyle = window.getComputedStyle(container);
  assert_equals(computedStyle.getPropertyValue("grid-template-rows"), "30px 30px 0px 0px");
});
</script>"""


class LaneHarnessTest(unittest.TestCase):
    def parse(self, source):
        with tempfile.TemporaryDirectory() as folder:
            name = FOLDER + "arbitrary.html"
            path = Path(folder) / name
            path.parent.mkdir(parents=True)
            path.write_text(source, encoding="utf-8")
            return lanes_harness.cases(path, name)

    def test_cssom_keeps_placement_and_cyclic_size_not_expected_tracks(self):
        row, = self.parse(FIXED)
        self.assertEqual(row["kind"], "resolved")
        self.assertEqual(row["line"], 10)
        self.assertEqual(row["expected"], ["30px 30px 0px 0px"])
        self.assertEqual(row["context"], dict(grid_profile=1, lane_probe=True, lane_rows=True,
                                              height=120))
        self.assertEqual(row["children"], [
            {"declarations": "height:100%;width:20px;grid-row:2"},
            {"declarations": "height:100%;width:20px"}])
        changed, = self.parse(FIXED.replace("30px 30px 0px 0px", "wrong"))
        request = protocol.request(0, row)
        self.assertEqual(protocol.request(0, changed), request)
        for before, after in [("120px", "180px"), ("grid-row:2", "grid-row:4"),
                              ("repeat(auto-fit", "repeat(auto-fill"), ("100%", "50%")]:
            changed, = self.parse(FIXED.replace(before, after))
            self.assertNotEqual(protocol.request(0, changed), request)

    def test_named_tracks_and_offset_width_use_the_same_fixed_descendant(self):
        source = HEAD + """
<div style="float:left"><div id="f" style="display:grid-lanes;max-width:900px;
grid-template-columns:repeat(auto-fit,minmax(30px,1fr))">
  <div style="grid-column:span 2"><div style="width:270px;height:120px"></div></div>
</div></div>
<script>
function checkTracks(id, property, expected, description) {
 test(() => {
   assert_equals(getComputedStyle(document.getElementById(id)).getPropertyValue(property), expected);
 }, description);
}
checkTracks("f", "grid-template-columns", "135px 135px", "tracks");
test(() => {assert_equals(document.getElementById("f").offsetWidth, 270);}, "offset");
</script>"""
        tracks, width = self.parse(source)
        self.assertEqual((tracks["expected"], width["property"], width["expected"]),
                         (["135px 135px"], "offsetWidth", ["270"]))
        self.assertEqual(tracks["context"], width["context"])
        self.assertEqual(tracks["context"]["max_width"], 900)
        self.assertEqual(tracks["context"]["float_room"], 784)
        self.assertNotIn("width", tracks["context"])
        self.assertEqual(tracks["children"], [dict(declarations="grid-column:span 2",
                                                   block_width=270, block_height=120)])
        bad, = self.parse(source.replace("getPropertyValue(property)", "gridTemplateRows"))
        self.assertEqual(bad["kind"], "unsupported")

    def test_image_ratio_requires_both_native_dimensions(self):
        image = dict(kind="resolved", property="rect-ratio", lane_read="#id", expected=["1"])
        for value in ["1", "nan nan", "1 inf", "0 0", "1 0", "50 49.9999", "2 2 2"]:
            with self.subTest(value=value):
                self.assertEqual(evaluate.compare(image, ("ok", value), [])["status"], "failed")
        result = evaluate.compare(image, ("ok", "45.25 45.25"), [])
        self.assertEqual((result["status"], result["lane_rect"]), ("passed", [45.25, 45.25]))

    def test_missing_target_or_untrusted_program_is_not_a_pass(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaisesRegex(ValueError, "untrusted"):
                lanes_getters._repeat_sources(Path(folder))
            with self.assertRaisesRegex(ValueError, "missing target"):
                lanes_getters.verify(Path(folder), [dict(context={"lane_probe": True})], None)

    @unittest.skipUnless(BASE.is_dir(), "requires local WPT cache")
    def test_original_getter_programs_read_only_the_supplied_trace(self):
        browser = cascade.browser_path()
        if not browser:
            self.skipTest("requires Chromium")
        sources = lanes_getters._repeat_sources(BASE)
        rows = grid_wpt.collect(BASE, inventory.inventory(BASE, sources), "harness", "*")
        self.assertEqual(len(rows), 22)
        for row in rows:
            row.update(status="failed", actual="wrong")
            if row["property"] == "offsetWidth":
                row["actual"] = "0"
            if row["property"] == "rect-ratio":
                row.update(lane_rect=[4, 3], actual=str(4 / 3))
        lanes_getters.verify(BASE, rows, browser)
        self.assertTrue(all(c["cssom_replay"] == "failed" and "error" not in c for c in rows))
        with self.assertRaisesRegex(ValueError, "incomplete WPT replay"):
            lanes_getters.verify(BASE, [dict(rows[0], lane_read="#wrong")], browser)
        rows[0].update(status="passed")
        lanes_getters.verify(BASE, rows[:1], None)
        self.assertEqual(rows[0]["status"], "unsupported")

    def test_never_skip_dynamic_assertions_or_unknown_layout(self):
        for before, after in [('});', '}); test(() => {assert_true(false);});'),
                              ("window.getComputedStyle", "window.fake"),
                              ("grid-template-rows\")", "grid-template-columns\")"),
                              ("grid-row:2", "grid-row:2;position:absolute"),
                              ("<div></div>", "<div>word</div>"),
                              ("<div></div>", '<div hidden></div>'),
                              ("<style>", '<style>body {width:100px}'),
                              ("<script>", '<script src="unknown.js"></script><script>'),
                              (".lanes > div", ".lanes div")]:
            with self.subTest(before=before):
                row, = self.parse(FIXED.replace(before, after))
                self.assertEqual(row["kind"], "unsupported")

    @unittest.skipUnless(BASE.is_dir(), "requires local WPT cache")
    def test_pinned_auto_repeat_programs(self):
        names = [f.relative_to(BASE).as_posix() for f in (BASE / FOLDER).rglob("*.html")]
        files = inventory.inventory(BASE, names)
        rows = grid_wpt.collect(BASE, files, "harness", "*")
        self.assertEqual(len({r["file"] for r in rows}), 18)
        self.assertEqual(len(rows), 22)
        self.assertEqual({r["kind"] for r in rows}, {"resolved"})
        self.assertEqual(sum(r["property"] == "offsetWidth" for r in rows), 1)
        image, = (r for r in rows if r["property"] == "rect-ratio")
        self.assertEqual(image["context"]["lane_image"], 1)
        self.assertEqual(len(image["children"]), 6)
        for child in image["children"]:
            self.assertEqual((child["image_width"], child["image_height"]), (113, 120))
            self.assertEqual(child["declarations"], "width:100%;height:auto;aspect-ratio:1")


if __name__ == "__main__":
    unittest.main()
