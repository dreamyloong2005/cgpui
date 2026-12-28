"""Grid baseline export vs independent Ahem reference in a single flex line."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, harness, protocol, wpt_replay
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
NAME = "alignment/grid-container-baseline-first-item-in-grid-order.html"
HTML = '''<link rel="stylesheet" href="/fonts/ahem.css">
<style>
.wrapper {display:inline-flex;align-items:baseline;font:20px/1 Ahem}
.grid {display:inline-grid;grid-template-columns:50px 40px;grid-template-rows:90px}
.first {align-self:baseline}
.last {align-self:last baseline}
</style>
<div class="wrapper"><span id="ref">X</span>
<div class="grid"><div class="first" id="a">A</div>
<div class="last" id="b">B</div></div></div>
<script>
const ASCENT=16;
function baselineOf(element){return element.getBoundingClientRect().top + ASCENT;}
test(()=>{
  const refBaseline=baselineOf(document.getElementById("ref"));
  const aBaseline=baselineOf(document.getElementById("a"));
  const bBaseline=baselineOf(document.getElementById("b"));
  assert_not_equals(aBaseline,bBaseline,"different");
  assert_equals(aBaseline,refBaseline,"first");
},"alignment");
document.querySelector(".wrapper").remove();
</script>'''


def bounds(ref=0, first=0, last=70):
    return (f"0 0 110 90 0 {ref} 20 20 20 0 90 90 20 {first} 50 20 70 {last} 40 20:"
            + "0 " * 40)


class BaselineHarnessTest(unittest.TestCase):
    def translate(self, html=HTML):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / NAME
            path.parent.mkdir()
            path.write_text(html, encoding="utf8")
            self.assertTrue(harness.matches(path))
            case, = harness.cases(path)
            return case

    def test_only_actual_reference_and_item_boxes_cross_the_wire(self):
        case = self.translate()
        self.assertEqual(case["kind"], "geometry")
        self.assertEqual(case["context"]["baseline_pair"], 1)
        ref, grid = case["children"]
        self.assertEqual(ref["space_width"], 20)
        self.assertIn("grid-template-columns:50px 40px", grid["template"])
        self.assertEqual([c["declarations"] for c in grid["children"]],
                         ["align-self:baseline", "align-self:last baseline"])
        self.assertEqual([c["assertion"] for c in case["checks"]],
                         ["assert_not_equals", "assert_equals"])
        changed = self.translate(HTML.replace("aBaseline,refBaseline", "bBaseline,refBaseline"))
        self.assertEqual(protocol.request(0, case), protocol.request(0, changed))
        self.assertEqual(geometry.compare_bounds(case, bounds())["status"], "passed")
        self.assertEqual(geometry.compare_bounds(changed, bounds())["status"], "failed")
        self.assertEqual(geometry.compare_bounds(case, bounds(last=0))["status"], "failed")
        self.assertEqual(geometry.compare_bounds(case, bounds(ref=.25))["status"], "failed")

    def test_no_unmodeled_flex_or_script(self):
        for before, after in (("inline-flex", "inline-block"), ("50px", "1fr"),
                              ("20px/1", "20px/1.5"), ("A</div>", "AA</div>"),
                              ("align-items:baseline", "align-items:center"),
                              ("const ASCENT=16", "const ASCENT=unknown"),
                              ("</script>", "test(()=>{});</script>"),
                              ("().top", "().left"), ("/fonts/ahem.css", "custom.css")):
            with self.subTest(after=after):
                self.assertEqual(self.translate(HTML.replace(before, after))["kind"], "unsupported")

    def test_pinned_testharness_uses_fractional_domrect_values(self):
        browser = cascade.browser_path()
        if not GRID.is_dir() or not browser:
            self.skipTest("requires Chromium and the pinned WPT cache")
        case, = harness.cases(GRID / NAME)
        case.update(file=NAME, **geometry.compare_bounds(case, bounds()))
        case["actual"][5] = .125
        wpt_replay.verify(GRID, {NAME: {"type": "testharness"}}, [case], browser)
        self.assertEqual(case["status"], "failed")
        self.assertEqual(case["replay_disagreement"], [1])

    def test_native_helper_is_not_part_of_grid_dispatch(self):
        folder = ROOT / "tests/ui"
        dispatch = (folder / "grid_wpt_boxes.hpp").read_text(encoding="utf8")
        helper = (folder / "grid_wpt_baseline.hpp").read_text(encoding="utf8")
        self.assertNotIn("block_baseline(", dispatch)
        self.assertIn("grid->block_baseline()", helper)
        self.assertIn("reference->grid_baseline(", helper)


if __name__ == "__main__":
    unittest.main()
