"""Offline testharness probes: validate setters, source assertions and fail-closed paths."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import definitions, definition_limits, definition_sources, geometry


class DefinitionProbesTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name) / "css-grid"
        self.grid.mkdir()

    def translate(self, name, html, script):
        path = self.grid / name
        self.assertTrue(definitions.matches(path))
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(html + "<script>" + script + "</script>", encoding="utf-8")
        return definitions.cases(path)

    def test_priority_reaches_native_parser_and_extra_assertions_reject(self):
        html = """<div id=target style="grid: 'a' !important"></div>"""
        js = """test(()=>{assert_equals(target.style.grid,'"a"');});"""
        probe, = self.translate("grid-important.html", html, js)
        self.assertEqual(probe["kind"], "specified")
        self.assertEqual(probe["declarations"], "grid: 'a' !important")
        self.assertEqual(probe["expected"], ['"a"'])
        invalid, = self.translate("grid-important.html", html, js + "assert_true(false);")
        self.assertEqual(invalid["kind"], "unsupported")

    def test_mixed_setter_empty_reset_and_retention_are_independent(self):
        js = """
        "use strict";
        const el=document.getElementById("target");
        const values=[["1px calc(10% / 2)","1px calc(5%)"],["10px","10px"]];
        for (const [value,expected] of values) {
          test(()=>{
            el.style.gridTemplateColumns="";
            el.style.gridTemplateColumns=value;
            assert_not_equals(el.style.gridTemplateColumns,"","The declaration is retained");
          }, `grid-template-columns accepts ${JSON.stringify(value)}`);
          test(()=>{
            el.style.gridTemplateColumns="";
            el.style.gridTemplateColumns=value;
            assert_equals(el.style.gridTemplateColumns,expected);
          }, `grid-template-columns serializes ${JSON.stringify(value)}`);
        }
        test(()=>{
          el.style.gridTemplateRows="";
          el.style.gridTemplateRows="100px";
          assert_equals(el.style.gridTemplateRows,"100px");
        },"grid-template-rows keeps mixed length + calc()");
        """
        cases = self.translate("grid-template-columns-mixed-calc.html", "<div id=target></div>", js)
        self.assertEqual([c["kind"] for c in cases], ["retained", "assigned"] * 2 + ["assigned"])
        self.assertEqual(cases[0]["to"], "grid-template-columns:1px calc(10% / 2)")
        self.assertEqual(cases[1]["expected"], ["1px calc(5%)"])
        self.assertEqual(cases[2]["to"], "grid-template-columns:10px")
        self.assertEqual(cases[4]["to"], "grid-template-rows:100px")

    def test_fractional_requires_exact_integer_bounds(self):
        html = ('<div id="target" style="display:grid;grid-template-columns:1fr 1fr 1fr;width:30px">'
                + "<div></div>" * 3 + "</div>")
        js = """test(()=>{
          const [a,b,c] = document.getElementById('target').children;
          assert_equals(a.getBoundingClientRect().width,10);
          assert_equals(b.getBoundingClientRect().width,10);
          assert_equals(c.getBoundingClientRect().width,10);
        });"""
        probe, = self.translate("grid-tracks-fractional-fr.html", html, js)
        self.assertEqual(probe["context"]["width"], 30)
        reply = "0 0 30 0 0 0 10 0 10 0 10 0 20 0 10 0:" + " 0" * 32
        self.assertEqual(geometry.compare_bounds(probe, reply)["status"], "passed")
        result = geometry.compare_bounds(probe, reply.replace("20 0 10", "20 0 9.9999"))
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["differences"][0]["index"], 3)

    def test_limits_reset_explicit_template_and_keep_signed_lines(self):
        js = """
        const target = document.querySelector("#target");
        const child1 = document.querySelector("#child1");
        const child2 = document.querySelector("#child2");
        test(()=>{
            target.style.gridTemplateRows = "repeat(12, 1px)";
            target.style.gridTemplateColumns = "repeat(15, 1px)";
            const height = getComputedStyle(target).height;
            const width = getComputedStyle(target).width;
            assert_equals(height, "12px", "height");
            assert_equals(width, "15px", "width");
            target.removeAttribute('style');
        }, "explicit");
        test(()=>{
            target.style.gridAutoRows = "1px";
            target.style.gridAutoColumns = "1px";
            child1.style.gridRowEnd = "8";
            child1.style.gridColumnEnd = "7";
            child2.style.gridRowStart = "-6";
            child2.style.gridColumnStart = "-9";
            const height = getComputedStyle(target).height;
            const width = getComputedStyle(target).width;
            assert_equals(height, "12px", "height");
            assert_equals(width, "14px", "width");
            target.removeAttribute('style');
            child1.removeAttribute('style');
            child2.removeAttribute('style');
        }, "implicit");
        """
        with patch.object(definition_limits, "PREFIX", sha256(b"").hexdigest()):
            first, second = self.translate("grid-definition/grid-limits-001.html", "", js)
        self.assertEqual(first["checks"][1]["authored"], "15")
        self.assertNotIn("repeat", second["declarations"])
        self.assertIn("grid-column-start:-9", second["children"][1]["declarations"])

    def test_tentative_does_not_silently_project_implicit_tracks(self):
        helper = self.grid / "grid-definition/support/testing-utils.js"
        helper.parent.mkdir(parents=True)
        helper.write_bytes(b"stub")
        html = """
        <link rel="stylesheet" href="/fonts/ahem.css">
        <script src="support/testing-utils.js"></script>
        <style>#grid{display:inline-grid;font:10px/1 Ahem;position:relative;width:100px}</style>
        <div id=grid><div>XX</div></div>
        """
        js = """
        function testSizeAndPositionOfItems(gridId, expectedItemData) {
          let grid = document.getElementById(gridId);
          assert_equals(grid.childElementCount, expectedItemData.length, "childElementCount");
          let props = ["offsetWidth", "offsetTop", "offsetHeight"];
          for (let i = 0; i < expectedItemData.length; ++i)
            for (let prop of props)
              assert_equals(grid.children[i][prop], expectedItemData[i][prop], "children[" + i + "]." + prop);
        }
        function testGrid(gridId, columnsStyle, rowsStyle, columnsComputedValue, rowsComputedValue, expectedItemData) {
          TestingUtils.testGridTemplateColumnsRows(gridId, columnsStyle, rowsStyle, columnsComputedValue, rowsComputedValue);
          test(function() {
            testSizeAndPositionOfItems(gridId, expectedItemData);
          }, "Children of '" + gridId + "' with: grid-template-columns: " + columnsStyle + "; and grid-template-rows: " + rowsStyle + ";");
        }
        setup({explicit_done: true});
        document.fonts.ready.then(()=>{
          testGrid("grid","60px","","60px","none",[
            {offsetLeft: 0,offsetWidth:60,offsetTop:0,offsetHeight:10},
          ]);
          done();
        });
        """
        name = "grid-definition/grid-inline-template-columns-rows-resolved-values-001.tentative.html"
        with patch.object(definition_sources, "HELPER", sha256(b"stub").hexdigest()):
            columns, rows, layout = self.translate(name, html, js)
            bad, = self.translate(name, html, js.replace("offsetTop:0", "extra:0"))
        self.assertEqual(bad["kind"], "unsupported")
        self.assertEqual(rows["expected"], ["none"])
        self.assertIn("grid-template-columns:60px", columns["declarations"])
        self.assertEqual(layout["children"][0]["word_0"], 20)
        self.assertEqual([m["key"] for m in layout["checks"]], ["width", "y", "height"])


if __name__ == "__main__":
    unittest.main()
