"""Offline extraction of literal testharness relative-box assertions."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import alignment_harness as alignment, protocol


OFFSET = """
function startEdgeOffset(id) {
  const item = document.getElementById(id);
  const gridRect = item.parentElement.getBoundingClientRect();
  const itemRect = item.getBoundingClientRect();
  return {left:itemRect.left-gridRect.left,top:itemRect.top-gridRect.top};
}
test(()=>{assert_equals(startEdgeOffset("sample").left,-25);},"unsafe center");
"""
LOOP = """
for (const item of document.querySelectorAll(".item")) {
  test(() => {
    const gridRect = item.parentElement.getBoundingClientRect();
    const itemRect = item.getBoundingClientRect();
    assert_equals(itemRect.left - gridRect.left, Number(item.dataset.expectedLeft), "x");
    assert_equals(itemRect.top - gridRect.top, Number(item.dataset.expectedTop), "y");
  }, `${item.getAttribute("style")} places the item's margin box within its grid area`);
}
"""


class AlignmentHarnessTest(unittest.TestCase):
    def test_adapter_has_a_focused_module(self):
        path = ROOT / "scripts/dev/grid_wpt_support/alignment_harness.py"
        self.assertEqual(Path(alignment.__file__).resolve(), path)
        self.assertFalse(alignment.matches(ROOT / alignment.POSITIONS))
        self.assertFalse(alignment.matches(ROOT / "alignment/grid-align-baseline-flex-001.html"))

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name) / "alignment"
        self.folder.mkdir()
        self.html = """
          <style>.grid {display:grid;grid-template:50px / 50px;}
            .item {width:100px;height:50px} .cell {grid-area:1 / 1 / 2 / 2}</style>
          <div class=grid><div id=sample class="cell item" style="justify-self: unsafe center"
             data-expected-left="-25" data-expected-top="0"></div></div>"""

    def extract(self, script, html=None, name="unsafe-overflow-001"):
        path = self.folder / f"grid-self-alignment-{name}.html"
        self.assertTrue(alignment.matches(path))
        path.write_text((html or self.html) + "<script>" + script + "</script>", encoding="utf8")
        return alignment.cases(path)

    def test_offsets_are_relative_and_never_in_layout_inputs(self):
        case, = self.extract(OFFSET)
        self.assertEqual(case["kind"], "geometry", case)
        child, = case["children"]
        self.assertEqual(child["width"], 100)
        self.assertIn("grid-area:1 / 1 / 2 / 2", child["declarations"])
        self.assertIn("justify-self:unsafe center", child["declarations"])
        check, = case["checks"]
        self.assertEqual((check["index"], check["relative_to"], check["key"], check["value"],
                          check["mode"]), (1, 0, "x", -25, "equals"))
        other, = self.extract(OFFSET.replace("-25", "44"))
        self.assertEqual(protocol.request(0, case), protocol.request(0, other))

    def test_dataset_loop_translates_every_matched_item_and_both_assertions(self):
        html = self.html + """
         <div class=grid><div class="item" style="align-self:end"
             data-expected-left="12" data-expected-top="55"></div></div>"""
        a, b = self.extract(LOOP, html, "positional-values-001")
        self.assertEqual([(c["key"], c["value"]) for c in a["checks"]], [("x", -25), ("y", 0)])
        self.assertEqual([c["value"] for c in b["checks"]], [12, 55])
        self.assertNotEqual(a["line"], b["line"])
        invalid, = self.extract(LOOP, html.replace('data-expected-top="55"', ''), "positional-values-001")
        self.assertEqual(invalid["kind"], "unsupported")

    def test_fit_content_direct_and_bound_reads(self):
        html = """
        <link rel="stylesheet" href="/fonts/ahem.css">
        <style>.grid {display:grid;grid-template:80px / 70px;font:20px/1 Ahem;}
          .item {height:40px;width:auto}</style>
        <div class=grid><div id=one class=item style="justify-self:center">XX XX</div></div>"""
        script = """
        setup({explicit_done:true});
        function itemMetrics(id) {
          const item = document.getElementById(id);
          const gridRect = item.parentElement.getBoundingClientRect();
          const itemRect = item.getBoundingClientRect();
          return {width:itemRect.width,height:itemRect.height,
                  left:itemRect.left-gridRect.left,top:itemRect.top-gridRect.top,};
        }
        document.fonts.ready.then(()=>{
          test(()=>{const metrics=itemMetrics("one");
                    assert_equals(metrics.width,70,"width");
                    assert_equals(metrics.left,0,"offset");},"first");
          test(()=>{assert_equals(itemMetrics("one").width,70,"width");},"second");
          done();
        });
        """
        a, b = self.extract(script, html, "fit-content-001")
        child, = a["children"]
        self.assertEqual((child["height"], child["min_content"], child["max_content"]), (40, 40, 100))
        self.assertNotIn("width", child)
        self.assertNotIn("relative_to", a["checks"][0])
        self.assertEqual([c["key"] for c in a["checks"]], ["width", "x"])
        self.assertEqual([c["value"] for c in b["checks"]], [70])
        invalid, = self.extract(script, html.replace("/fonts/ahem.css", "x.css"), "fit-content-001")
        self.assertEqual(invalid["kind"], "unsupported")

    def test_changed_helper_or_partial_scripts_fail_closed(self):
        for script, html in [(OFFSET.replace("gridRect.left", "gridRect.top"), self.html),
                             (OFFSET.replace("-25", "offset()"), self.html),
                             (OFFSET + "assert_true(false);", self.html),
                             (OFFSET, self.html + "<script>test(()=>{});</script>"),
                             (OFFSET, self.html.replace(".grid", ".grid:hover")),
                             (OFFSET, self.html.replace("display:grid", "display:grid;padding:3px")),
                             (OFFSET, self.html.replace("50px / 50px", "50px / auto")),
                             (OFFSET, self.html.replace("width:100px", "width:-1px")),
                             (OFFSET, self.html.replace("id=sample", "onclick=x id=sample")),
                             (OFFSET, self.html.replace("id=sample", "id=other"))]:
            with self.subTest(script=script, html=html):
                invalid, = self.extract(script, html)
                self.assertEqual(invalid["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
