"""Static CSSOM assignment extraction; no JS, browser, network or native build."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import definition_sources, definitions, protocol


class DefinitionsTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name)
        helper = self.grid / "grid-definition/support/testing-utils.js"
        helper.parent.mkdir(parents=True)
        helper.write_bytes(b"/* placeholder for pinned helper, never executed */")
        signature = patch.object(definition_sources, "HELPER", sha256(helper.read_bytes()).hexdigest())
        signature.start()
        self.addCleanup(signature.stop)

    def translate(self, js, content="", style="", algorithm=False, helper=True):
        path = self.grid / ("layout-algorithm/grid-flex-track-intrinsic-sizes-001.html"
                            if algorithm else "grid-definition/grid-support-repeat-001.html")
        path.parent.mkdir(exist_ok=True)
        self.assertTrue(definitions.matches(path))
        src = ("../grid-definition/" if algorithm else "") + "support/testing-utils.js"
        script = f'<script src="{src}"></script>' if helper else ""
        path.write_text(f"""
        {script}
        <link rel="stylesheet" href="/fonts/ahem.css">
        <style>.grid {{ display:grid; width:50px; height:60px; }} {style}</style>
        <div class="grid" id="grid">{content}</div>
        <div class="grid" id="other"></div>
        <script>{js}</script>""", encoding="utf-8")
        return definitions.cases(path)

    def test_write_history_and_independent_resets(self):
        results = self.translate("""
        TestingUtils.testGridTemplateColumnsRows("grid","5px","2em","5px","20px");
        TestingUtils.testGridTemplateColumnsRows("other","1fr","9px","50px","9px");
        document.getElementById("grid").style.gridTemplateRows = "";
        TestingUtils.testGridTemplateColumnsRows("grid","bad","auto","5px",["60px","60.0px"]);
        """, "<div>AB CD<br>E</div>", ".grid {font:10px/1 Ahem;}")
        self.assertEqual(len(results), 6)
        columns, rows = results[-2:]
        self.assertEqual(columns["kind"], "assigned")
        self.assertEqual(columns["underlying"], "resolved")
        self.assertEqual(columns["context"], dict(width=50, height=60, em=10))
        self.assertEqual(columns["to"], rows["to"])
        self.assertEqual(columns["to"].split("\x1e"), [
            "grid-template-columns:5px", "grid-template-columns:bad", "grid-template-rows:auto"])
        self.assertEqual(rows["expected"], ["60px", "60.0px"])
        self.assertEqual(columns["children"][0]["word_2"], -2)
        self.assertEqual(columns["children"][0]["max_content"], 50)
        self.assertEqual(len(protocol.request(0, columns).splitlines()), 1)

    def test_area_assignments_keep_alternatives(self):
        first, second = self.translate("""
        TestingUtils.testGridTemplateAreas('grid', '"a   b"', ['"a b"','"a   b"']);
        TestingUtils.testGridTemplateAreas('grid', 'invalid', '"a b"');
        """)
        self.assertEqual(first["underlying"], "computed")
        self.assertEqual(first["expected"], ['"a b"', '"a   b"'])
        self.assertEqual(second["to"], 'grid-template-areas:"a   b"\x1egrid-template-areas:invalid')

    def test_specified_helper_and_clear(self):
        results = self.translate("setup({explicit_done:true});" + definition_sources.LOCAL + """
        document.fonts.ready.then(() => {
          testGridTemplateColumnsRows("repeat(1, auto)");
          style.gridTemplateColumns = "";
          style.gridTemplateRows = "";
          testGridTemplateColumnsRows("repeat(-1, auto)", "");
          done();
        });""", helper=False)
        self.assertEqual(len(results), 4)
        self.assertEqual(results[0]["underlying"], "specified")
        self.assertEqual(results[0]["expected"], ["repeat(1, auto)"])
        self.assertEqual(results[-1]["expected"], [""])
        self.assertNotIn("repeat(1,", results[-1]["to"])

    def test_intrinsic_minimum_is_not_a_preferred_size(self):
        rows = self.translate("""
        const item = document.getElementById("item");
        let testset = "unlabeled";
        function checkTrackSizes(span, trackList, expected) {
          item.style.gridColumn = item.style.gridRow = `span ${span}`;
          TestingUtils.testGridTemplateColumnsRows("grid", trackList, trackList,
                                                   expected, expected, testset);
        }
        checkTrackSizes(1, "1fr", "100px");
        item.style.minWidth = "min-content";
        item.style.minHeight = "50px";
        checkTrackSizes(2, "0fr auto", "100px 0px");
        """, '<div id="item"></div>',
            '#item::before {content:"";display:block;width:100px;height:80px;}', algorithm=True)
        self.assertEqual(len(rows), 4)
        first, last = rows[0]["children"][0], rows[-1]["children"][0]
        self.assertNotIn("min_width", first)
        self.assertNotIn("width", last)
        self.assertEqual(last["min_width"], 100)
        self.assertEqual(last["min_height"], 50)
        self.assertEqual(last["line_height"], 80)
        self.assertEqual(last["declarations"], "grid-column:span 2;grid-row:span 2")

    def test_reject_unverified_or_dynamic_fixtures(self):
        call = 'TestingUtils.testGridTemplateAreas("grid", "none", "none");'
        for code in ("if(false)" + call, call + "unknown();", call.replace('"none"', "x"),
                     call.replace("none", "none;direction:rtl"), call.replace("grid", "missing")):
            with self.subTest(code=code):
                row, = self.translate(code)
                self.assertEqual(row["kind"], "unsupported")
        with patch.object(definition_sources, "HELPER", "unexpected"):
            self.assertEqual(self.translate(call)[0]["kind"], "unsupported")
        self.assertEqual(self.translate(call, style="div { width:10px }")[0]["kind"], "unsupported")

    def test_minimum_content_box_and_native_intrinsic_keywords(self):
        path = self.grid / "layout-algorithm/grid-automatic-minimum-for-auto-rows-001.html"
        path.parent.mkdir()
        self.assertTrue(definitions.matches(path))
        path.write_text("""
        <link rel="stylesheet" href="/fonts/ahem.css">
        <style>
          .grid {display:grid; width:30px; font:10px/1 Ahem;grid-template-rows:auto}
          .item {min-height:40px; padding:8px 0px; border:5px solid blue}
          .keyword {min-height:max-content; padding:8px 0px; border:5px solid blue}
          .inline {min-width:max-content}
        </style>
        <div class="grid" id="a"><div class="item"">XX<br>XXX</div></div>
        <div class="grid" id="b"><div class="keyword">XX X</div></div>
        <div class="grid" id="c"><div class="inline">XX X</div></div>
        <script>
          function testGridRowsValues(id, computedRowValue) {
            assert_equals(window.getComputedStyle(document.getElementById(id))
                          .getPropertyValue('grid-template-rows'), computedRowValue);
          }
          setup({explicit_done:true});
          document.fonts.ready.then(()=>{
            test(()=>{
              testGridRowsValues('a','66px');
              testGridRowsValues('b','46px');
              testGridRowsValues('c','10px');
            },'automatic minimum');
            done();
          });
        </script>""", encoding="utf-8")
        projected, block, inline = definitions.cases(path)
        self.assertEqual(projected["kind"], "resolved")
        self.assertEqual(projected["property"], "grid-template-rows")
        item, = projected["children"]
        self.assertEqual(item["min_height"], 66)
        self.assertEqual(item["word_1"], -2)
        self.assertEqual(item["max_content"], 30)
        for result, axis in ((block, "height"), (inline, "width")):
            self.assertEqual(result["kind"], "resolved")
            item, = result["children"]
            self.assertNotIn("min_" + axis, item)
            self.assertEqual(item["declarations"], "min-" + axis + ":max-content")
            self.assertEqual(item["word_0"], 20)
            self.assertEqual(item["word_1"], 10)
        self.assertEqual(block["children"][0]["padding_bottom"], 13)


if __name__ == "__main__":
    unittest.main()
