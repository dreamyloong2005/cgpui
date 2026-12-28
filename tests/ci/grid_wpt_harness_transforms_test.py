"""Regression tests for the fixed-track, dynamic transform scroll adapter."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import harness, protocol

PAGE = """
<style>
.scroller {display:grid; grid-template-columns:200px; grid-template-rows:300px;
           width:75px; height:85px; padding:3px}
.scroller > div {width:12px; height:13px}
</style>
<div class="scroller" style="overflow:hidden"><div></div></div>
<div class="scroller" style="overflow:auto"><div></div></div>
<script>
for (const scroller of document.querySelectorAll(".scroller")) {
  test(() => {
    assert_equals(scroller.scrollWidth, 206, "before");
    assert_equals(scroller.scrollHeight, 306, "before");
    scroller.firstElementChild.style.transform = "translateX(70px)";
    assert_equals(scroller.scrollWidth, 206, "after");
    assert_equals(scroller.scrollHeight, 306, "after");
  }, `overflow: ${scroller.style.overflow}`);
}
</script>
"""


class TransformHarnessTest(unittest.TestCase):
    def translate(self, source=PAGE):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "grid-model" / "grid-scrollable-overflow-dynamic-transform-001.html"
            path.parent.mkdir()
            path.write_text(source, encoding="utf-8")
            self.assertTrue(harness.matches(path))
            return harness.cases(path)

    def test_same_grid_receives_two_phases_for_each_overflow_mode(self):
        rows = self.translate()
        self.assertEqual([r["overflow"] for r in rows], ["hidden", "auto"])
        for r in rows:
            self.assertEqual(r["kind"], "relayout")
            self.assertEqual(r["phases"], 2)
            self.assertEqual(r["to"], "none\x1e70")
            self.assertEqual(r["context"]["padding_left"], 3)
            self.assertEqual(r["children"], [{"width": 12, "height": 13}])
            self.assertEqual(r["expected"], ["206 306 206 306"])
        changed = self.translate(PAGE.replace("206", "912"))
        self.assertNotEqual(rows[0]["expected"], changed[0]["expected"])
        self.assertEqual(protocol.request(0, rows[0]), protocol.request(0, changed[0]))

    def test_unrecognized_script_or_styling_is_not_run(self):
        for old, new in (("translateX", "translateY"), ("70px", "70%"),
                         ("200px", "60px"), ("overflow:auto", "overflow:visible"),
                         ("scrollHeight", "offsetHeight"), ("</script>", "fail();</script>")):
            error, = self.translate(PAGE.replace(old, new))
            self.assertEqual(error["kind"], "unsupported")

    def test_shared_harness_uses_focused_dispatch(self):
        source = ROOT / "scripts/dev/grid_wpt_support"
        generic = (source / "harness.py").read_text(encoding="utf-8")
        dispatch = (source / "harness_dispatch.py").read_text(encoding="utf-8")
        self.assertIn("from .harness_dispatch import probe_for", generic)
        self.assertNotIn("translateX", generic + dispatch)
        self.assertIn("from .harness_transforms import extract", dispatch)
        self.assertLessEqual(len(generic.splitlines()), 210)
        self.assertLessEqual(len(dispatch.splitlines()), 70)


if __name__ == "__main__":
    unittest.main()
