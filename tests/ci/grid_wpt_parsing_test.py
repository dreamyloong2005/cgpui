"""Check the Grid WPT static adapter offline; no JavaScript runtime needed."""

from collections import Counter
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.parsing import cases
from grid_wpt_support.parsing_literals import Literals

REV = "ecc74141f71eda7b46d1ec2eb35d53f628ceb670"
PARSING = ROOT / "build/grid-wpt" / REV / "upstream/css/css-grid/parsing"


class GridWptParsingTest(unittest.TestCase):
    def read(self, source, name="sample.html"):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / name
            path.write_text(source, encoding="utf-8")
            return cases(path)

    def test_validity_and_value_are_independent(self):
        records = self.read(r"""
<script>
// test_invalid_value("grid-area", "skipped");
test_valid_value("grid-column",
                 "\\31st / \\31 st", ["\\31 st", "\\31st"]);
test_valid_value("grid-row", "π");
test_invalid_value("grid-area", "auto / 0");
</script>""")
        self.assertEqual([r["line"] for r in records], [4, 4, 6, 6, 7])
        self.assertEqual([r["kind"] for r in records],
                         ["valid", "specified", "valid", "specified", "invalid"])
        self.assertEqual(records[0]["declarations"], r"grid-column:\31st / \31 st")
        self.assertEqual(records[1]["expected"], [r"\31 st", r"\31st"])
        self.assertEqual(records[3]["expected"], ["π"])
        self.assertTrue(records[3]["roundtrip"])
        self.assertEqual(records[-1]["expected"], [])

    def test_no_javascript_execution_or_comment_matches(self):
        records = self.read("""<script>
const irrelevant = 'test_invalid_value("grid","none")';
/* test_valid_value("grid","none") */
function hidden() { test_valid_value("grid","none"); }
test_valid_value("grid", document.cookie);
test_computed_value("grid", "none", getExpectation());
test_other("grid", "none");
</script>""")
        self.assertEqual(len(records), 4)
        self.assertTrue(all(r["kind"] == "unsupported" and r["reason"] for r in records))

    def test_literal_subset_and_limits(self):
        values = Literals("""({a: 0, b: -0.3, x: [4, .5],}, 'ab' + 'c')""", 1)
        self.assertTrue(values.take("("))
        self.assertEqual(values.sequence(")"), [{"a": 0, "b": -0.3, "x": [4, .5]}, "abc"])
        nested = "[" * 22 + "'auto'" + "]" * 22
        record, = self.read(f"<script>test_valid_value('grid', 'auto', {nested});</script>")
        self.assertEqual(record["kind"], "unsupported")

    def test_unknown_property_and_mixed_inline_assertions_are_recorded(self):
        records = self.read("""<script>
test_valid_value("grid-area","auto");
test_valid_value("color","red");
test_shorthand_value("grid-row", "2", {"grid-row-start": "2", "margin": "0"});
test(() => assert_true(document.activeElement));
</script>""")
        self.assertEqual(records[2]["kind"], "unsupported")
        self.assertEqual(records[3]["property"], "grid-row-start")
        self.assertEqual(records[4]["kind"], "unsupported")
        self.assertIn("longhand", records[5]["reason"])
        self.assertIn("inline assertion", records[6]["reason"])

    def test_crash_fixture_requires_exact_loop_and_bounded_input(self):
        loop = """<script>
let value = '';
for (let i = 0; i < 100000; ++i) {
 value += \x60 repeat(1000, \x24{i}px)\x60;
}
document.body.style.gridTemplateColumns = value;
document.body.textContent = 'PASS';
</script>"""
        record, = self.read(loop)
        self.assertEqual(record["kind"], "stress")
        self.assertEqual(record["context"], {"repeat_count": 100000})
        self.assertEqual(record["expected"], ["no crash"])
        for bad in ("100001", "readLimit()"):
            record, = self.read(loop.replace("100000", bad))
            self.assertEqual(record["kind"], "unsupported")

    def test_shorthand_longhands_and_empty_serialization(self):
        records = self.read("""<script>
test_shorthand_value('grid-area', 'a / ' + 'b', {
  'grid-row-start': 'a', 'grid-column-start': 'b',
});
test_shorthand_roundtrip('grid-template:none;', {'grid':'', 'grid-template':'none'},
                         ['grid-template: none;']);
testValidGridTemplate('auto', 'auto', '"a" "b"', '');
</script>""")
        self.assertEqual(records[0]["declarations"], "grid-area:a / b")
        self.assertEqual([r["property"] for r in records[:2]],
                         ["grid-column-start", "grid-row-start"])
        self.assertEqual(records[1]["expected"], ["a"])
        self.assertEqual(records[2]["kind"], "longhands")
        self.assertEqual(records[2]["expected"], ["grid-column-start grid-row-start"])
        self.assertEqual(records[3]["expected"], [""])
        self.assertFalse(records[3]["roundtrip"])
        self.assertEqual(records[5]["property"], "cssText")
        self.assertEqual(records[5]["kind"], "contains")
        self.assertEqual(records[5]["expected"], ["grid-template: none;"])
        self.assertEqual(records[6]["expected"], [""])
        self.assertIn('grid-template-areas:"a" "b"', records[6]["declarations"])

    def test_block_computed_vs_grid_resolved(self):
        html = """<style>
#container { container-type: inline-size; width: 100px; }
#target { display: block; width: 300px; font-size: 40px; }
#child { width: 30px; height: 60px; }
</style>
<div id="container"><div id="target"><div id="child"></div></div></div>
<script>
test_computed_value("grid-template-columns", "1em", "40px");
test_computed_value("grid-column", "auto / auto", ["auto", "auto / auto"]);
</script>"""
        block, item = self.read(html)
        self.assertEqual(block["kind"], "computed")
        self.assertEqual(block["context"], {"width": 300, "em": 40, "container_width": 100,
                                             "declarations": "display:block"})
        self.assertEqual(block["declarations"], "grid-template-columns:1em")
        for display in ("none", "contents", "inline flex"):
            probe, _ = self.read(html.replace("display: block", "display: " + display))
            self.assertEqual(probe["context"]["declarations"], "display:" + display)
            self.assertEqual(probe["kind"], "computed")
        self.assertTrue(item["roundtrip"])
        grid, item = self.read(html.replace("display: block", "display: grid"))
        self.assertEqual(grid["kind"], "resolved")
        self.assertEqual(item["kind"], "computed")
        self.assertEqual(grid["children"], [{"declarations": "", "width": 30, "height": 60}])

    def test_implicit_and_auto_repeat_placement(self):
        records = self.read("""<style>#target{display:grid; width:100px;}</style>
<div id=target><div style='grid-column:7'></div><div id=child></div></div>
<script>
grid_template_columns("none", "10px");
let style3 = "[a] repeat(auto-fit, 25px)";
let cols = new GridChildHelper(gridChildHelperCol, style3);
cols.runTest(2, "25px 25px 0px 0px");
cols.runTest("3 / span 2", "25px 0px 25px 25px");
</script>""")
        self.assertFalse(records[0]["roundtrip"])
        self.assertTrue(records[1]["roundtrip"])
        self.assertEqual(records[1]["children"][1]["declarations"], "grid-column:2")
        self.assertEqual(records[2]["children"][1]["declarations"], "grid-column:3 / span 2")
        self.assertEqual(records[2]["children"][0]["declarations"], "grid-column:7")

    def test_ahem_intrinsic_widths_come_from_markup(self):
        record, = self.read("""<style>
.box { display:grid; font: 10px/1 Ahem; grid-template-columns:min-content auto; }
.wrap { width:10px; }
</style><div class=wrap><div id=g class=box>
<div style='grid-column: 1 / -1;'>XX   XXX</div>
</div></div>
<script>testGridColumnsValues("g","15px 15px");</script>""")
        self.assertEqual(record["kind"], "resolved")
        self.assertEqual(record["context"], {"width": 10, "em": 10})
        self.assertEqual(record["children"], [
            dict(declarations="grid-column:1 / -1", min_content=30, max_content=60,
                 word_0=20, word_1=30, line_height=10, space_width=10)])

    def test_legacy_get_set_and_invalid_default(self):
        records = self.read("""<script>
function testGridDefinitionsSetJSValues(columnValue, rowValue) {
  element.style.font = "10px Ahem";
  element.style.width = "800px";
}
function testGridDefinitionsSetBadJSValues(columnValue, rowValue) {
  assert_equals(getComputedStyle(element).gridTemplateColumns, "none");
  assert_equals(getComputedStyle(element).gridTemplateRows, "none");
}
testGridDefinitionsSetJSValues("5em", "auto", "50px", "0px");
testGridDefinitionsSetBadJSValues("none auto", "auto none");
</script>""")
        self.assertEqual(records[0]["expected"], ["50px"])
        self.assertEqual(records[1]["expected"], ["5em"])
        self.assertEqual(records[0]["context"], {"em": 10, "width": 800})
        self.assertEqual(records[4]["kind"], "invalid")
        self.assertEqual(records[5]["expected"], ["none"])

    def test_legacy_inheritance_preserves_parent_not_expected_tracks(self):
        result, = self.read("""<script>
function testInherit() {
  parentElement.style.width = "800px";
  parentElement.style.height = "600px";
  parentElement.style.font = "10px Ahem";
  parentElement.style.gridTemplateColumns = "50px 1fr [last]";
  element.style.gridTemplateColumns = "inherit";
  assert_equals(getComputedStyle(element).gridTemplateColumns, "50px 0px [last]");
}
testInherit();
</script>""")
        self.assertEqual(result["context"], {"parent_width": 800, "parent_height": 600, "em": 10})
        self.assertEqual(result["underlying"], "grid-template-columns:50px 1fr [last]")
        self.assertEqual(result["declarations"], "grid-template-columns:inherit")
        self.assertEqual(result["expected"], ["50px 0px [last]"])

    @unittest.skipUnless(PARSING.is_dir(), "pinned WPT cache not populated")
    def test_pinned_corpus_keeps_original_611_acceptance_inputs(self):
        digest = hashlib.sha256()
        counts = Counter()
        for path in sorted(PARSING.glob("*.html")):
            records = cases(path)
            self.assertTrue(records)
            for case in records:
                counts[case["kind"]] += 1
                if case["kind"] == "unsupported":
                    self.assertTrue(case["reason"])
                elif case["kind"] in ("specified", "resolved", "computed"):
                    self.assertTrue(case["expected"])
                elif path.name.endswith(("-valid.html", "-invalid.html")):
                    key = f"{int(case['kind']=='valid')} {path.name}:{case['line']}"
                    digest.update(f"{key} {case['declarations']}\n".encode("utf-8"))
        self.assertEqual(digest.hexdigest(),
                         "dbbcd2445dce5c13572f2c7d23f94067eabca293068e9f0347aa888b96a9e2e4")
        self.assertGreaterEqual(counts["specified"], 648)
        self.assertGreaterEqual(counts["resolved"], 285)
        self.assertGreaterEqual(counts["computed"], 191)
        self.assertEqual(counts["longhands"], 61)
        self.assertEqual(counts["stress"], 1)
        self.assertEqual(counts["contains"], 6)


if __name__ == "__main__":
    unittest.main()
