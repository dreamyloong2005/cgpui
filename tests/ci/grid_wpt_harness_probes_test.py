"""Offline probes for Grid item display, orphan subgrid and image assertions."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import geometry, harness, harness_image_sizes, harness_subgrid, images, protocol

DISPLAY = """
function testComputedStyleDisplay(element, value) {
    assert_equals(getComputedStyle(element).getPropertyValue("display"), value,
                  "getComputedStyle() display should be '" + value + "'");
}
"""
INLINE = """
function testStyleDisplay(element, value) {
    assert_equals(element.style.display, value, "Style display should be '" + value + "'");
}
"""


class StandaloneProbesTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "css-grid"

    def translate(self, name, html, js):
        path = self.root / name
        self.assertTrue(harness.matches(path))
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_text(html + "<script>" + js + "</script>", encoding="utf-8")
        return harness.cases(path)

    def test_item_display_is_not_precomputed(self):
        html = """
          <style>.parent {display:inline-grid} .fl {float:right} #item {display:inline-flex}</style>
          <div class=parent><div class=fl id=item></div></div>"""
        js = DISPLAY + """
          var target = document.getElementById("item");
          test(function() {testComputedStyleDisplay(target, "flex");}, "computed");"""
        path = "grid-model/grid-computed-value-display-floated-items-001.html"
        row, = self.translate(path, html, js)
        self.assertEqual(row["kind"], "item-display")
        self.assertEqual(row["underlying"], "display:inline-grid")
        self.assertIn("float:right", row["declarations"])
        self.assertIn("display:inline-flex", row["declarations"])
        self.assertEqual(row["expected"], ["flex"])
        for extra in ("assert_true(false);", "if (false) {}"):
            bad, = self.translate(path, html, js + extra)
            self.assertEqual(bad["kind"], "unsupported")

    def test_js_and_stylesheet_getters_are_separate(self):
        html = """<style>.panel{display:grid}</style>
                  <div class=panel id=first></div><div id=second></div>"""
        js = INLINE + DISPLAY + """
          var a = document.getElementById("first");
          test(function(){testComputedStyleDisplay(a,"grid");},"sheet");
          var b = document.getElementById("second");
          b.style.display="inline-grid";
          test(function(){testStyleDisplay(b,"inline-grid");
                          testComputedStyleDisplay(b,"inline-grid");},"inline");"""
        path = "grid-model/grid-support-display-001.html"
        first, second, third = self.translate(path, html, js)
        self.assertEqual([p["kind"] for p in (first, second, third)],
                         ["computed", "specified", "computed"])
        self.assertEqual(second["declarations"], "display:inline-grid")
        bad, = self.translate(path, html, js.replace("b.style.display=", "b.style.width="))
        self.assertEqual(bad["kind"], "unsupported")

    def test_minimums_preserve_display_ancestry(self):
        html = """<style>.none{display:none}.grid{display:grid}.min-wh{min-height:auto;min-width:auto}</style>
          <div class=none><div class=grid><div class=min-wh></div></div></div>"""
        js = """const tests=[{description:"hidden", computed:"0px"}];
          const testElements=document.querySelectorAll(".min-wh");
          let testNo=0;
          for(let testElement of testElements){
            test(()=>{
              assert_equals(getComputedStyle(testElement).minWidth,tests[testNo].computed);
              assert_equals(getComputedStyle(testElement).minHeight,tests[testNo].computed);
            },tests[testNo].description);
            testNo++;
          }"""
        path = "grid-items/grid-item-min-auto-size-001.html"
        rows = self.translate(path, html, js)
        self.assertEqual([r["property"] for r in rows], ["min-width", "min-height"])
        for row in rows:
            self.assertEqual(row["kind"], "item-minimum")
            self.assertEqual(row["expected"], ["0px"])
            self.assertEqual(row["underlying"], "display:none\x1edisplay:grid\x1edisplay:block")
            self.assertEqual(row["declarations"], "min-height:auto;min-width:auto")
        bad, = self.translate(path, html * 2, js)
        self.assertEqual(bad["kind"], "unsupported")
        bad, = self.translate(path, html, js.replace("minHeight", "maxHeight"))
        self.assertEqual(bad["kind"], "unsupported")

    def test_hit_point_uses_native_float_overlap_and_dom_identity(self):
        html = """<div style="display:grid">
                    <div style="height:35px">
                      <div id=leaf style="float:left;width:40%;height:90px"></div>
                    </div>
                    <div id=next style="height:40px"></div>
                  </div>"""
        js = """test(()=>{
          assert_equals(document.elementFromPoint(82,58),document.getElementById('next'));
        });"""
        path = "grid-model/grid-item-hit-test.html"
        row, = self.translate(path, html, js)
        self.assertEqual(row["kind"], "hit")
        self.assertEqual(row["expected"], ["4"])
        self.assertEqual(row["context"], dict(width=784, hit_x=74, hit_y=50))
        host, leaf, sibling = protocol.flatten(row["children"])
        self.assertEqual(host["child_count"], 1)
        self.assertEqual(leaf["width_percent"], 40)
        self.assertEqual([b["height"] for b in (host, leaf, sibling)], [35, 90, 40])
        changed, = self.translate(path, html, js.replace("'next'", "'leaf'"))
        self.assertEqual(changed["expected"], ["3"])
        self.assertEqual(protocol.request(0, changed), protocol.request(0, row))
        for bad in (html.replace("float:left", "float:right"), html.replace("40%", "90px")):
            unsupported, = self.translate(path, bad, js)
            self.assertEqual(unsupported["kind"], "unsupported")

    def test_manual_comparison_order_is_bijective(self):
        html = """
          <style>.root {width:200px;display:inline-block}
            .grid {display:grid;grid-template-columns:subgrid repeat(auto-fill,[x])}</style>
          <div class=root><div class=grid><div style="grid-column:y -3"></div></div></div>"""
        path = "subgrid/repeat-auto-fill-009.html"
        js = 'const expectedResults=["75px 125px"];loop'
        with patch.object(harness_subgrid, "LOOP", sha256(b"loop").hexdigest()):
            row, = self.translate(path, html, js)
            self.assertEqual(row["expected"], ["75px 125px"])
            self.assertEqual(row["children"], [dict(declarations="grid-column:y -3")])
            self.assertEqual(row["context"]["width"], 200)
            self.assertIn("subgrid repeat", row["declarations"])
            for body, script in ((html * 2, js), (html, js + " more")):
                bad, = self.translate(path, body, script)
                self.assertEqual(bad["kind"], "unsupported")

    def test_all_image_assertions_retain_native_width_basis(self):
        html = """
          <style>.small {width:10px} .big {width:150px} .child {width:100%}</style>
          <body onload="document.fonts.ready.then(() => { runTests(); })">
          <div id=g class="big small" style="display:inline-grid">
            <span style="width:12px;height:25px"></span>
            <img id=i class=child src="support/example.png">
          </div>"""
        js = """helper
function runTests() {
  checkGridSizeTracksAndImageSize("g","i","150px","100px","150px","25px 75px","150px","75px");
  done();
}"""
        path = "grid-items/grid-minimum-size-grid-items-021.html"
        with patch.object(harness_image_sizes, "HELPER", sha256(b"helper\n").hexdigest()), \
             patch.object(images, "load", return_value=dict(image_width=400, image_height=200)):
            columns, rows, box = self.translate(path, html, js)
            self.assertEqual(columns["expected"], ["150px"])
            self.assertEqual(rows["expected"], ["25px 75px"])
            self.assertEqual(box["context"]["width"], 150)
            self.assertEqual(box["children"][1],
                             dict(declarations="", image_width=400, image_height=200, width_percent=100))
            self.assertEqual([c["index"] for c in box["checks"]], [0, 0, 2, 2])
            self.assertEqual([c["authored"] for c in box["checks"]], ["150", "100", "150", "75"])
            bad, = self.translate(path, html, js + "extra();")
            self.assertEqual(bad["kind"], "unsupported")

    def test_subgrid_width_uses_actual_native_offsets(self):
        html = """
          <style>#wrapper{width:300px} #outer{display:grid;grid-template-columns:repeat(5,1fr)}
            #subgrid{display:grid;grid-template-columns:subgrid;grid-column:1/-1;gap:9rem;
                     max-width:45ch;box-sizing:border-box;margin:0;padding:0}
            #child{grid-column:1/-1;height:16px}</style>
          <div id=wrapper><div id=outer><div id=subgrid><div id=child></div></div></div></div>"""
        js = """test(()=>{
            const wrapper=document.getElementById("wrapper");
            const outer=document.getElementById("outer");
            const subgrid=document.getElementById("subgrid");
            const child=document.getElementById("child");
            assert_less_than_equal(outer.offsetWidth,wrapper.offsetWidth,"outer");
            assert_less_than_equal(subgrid.offsetWidth,outer.offsetWidth,"subgrid");
            assert_less_than_equal(child.offsetLeft+child.offsetWidth,
                                   subgrid.offsetLeft+subgrid.offsetWidth,"child");
          },"width");"""
        path = "subgrid/subgrid-own-column-gap-does-not-inflate-intrinsic-width.html"
        row, = self.translate(path, html, js)
        self.assertEqual(row["context"]["width"], 300)
        self.assertIn("max-width:45ch", row["children"][0]["declarations"])
        self.assertIn("gap:9rem", row["children"][0]["template"])
        compare = lambda raw: geometry.compare_bounds(row, raw + ":" + "0 " * 24)
        # Round the two independent CSSOM View integer getters, not their sum.
        ok = compare("0 0 300 16   1 0 299 16   1.4 0 299.4 16")
        self.assertEqual(ok["status"], "passed")
        fail = compare("0 0 301 16   0 0 302 16   1.6 0 300.6 16")
        self.assertEqual([d["actual"] for d in fail["differences"]], [301, 302, 303])
        self.assertEqual([d["limit"] for d in fail["differences"]], [300, 301, 302])
        bad, = self.translate(path, html, js.replace("child.offsetLeft", "outer.offsetLeft"))
        self.assertEqual(bad["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
