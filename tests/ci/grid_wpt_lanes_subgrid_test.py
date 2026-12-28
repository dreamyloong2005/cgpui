"""Test native subgrid translation and the fail-closed JavaScript boundary."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_subgrid, parsing, protocol

SAMPLE = """
<style>
.parent {display:inline grid-lanes;grid-template-rows:20px 10px}
.subgrid {display:grid;grid-row:1/span 2;writing-mode:vertical-lr}
item { min-height:0; min-width:10px; grid-column:x -2 / x -1; }
</style>
<div class="parent"><div class="subgrid" id="t" style="grid-template-columns:subgrid [x]">
<item></item></div></div>
<script>
const expectedResults = [["t",  "untrusted expectation"]];
for (const [id, expected] of expectedResults) {
  test(() => {
    const el = document.getElementById(id);
    assert_equals(getComputedStyle(el).gridTemplateColumns, expected);
  });
}
</script>"""


class NestedLaneTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.file = self.root / lanes_subgrid.FOLDER / "row-subgrid-auto-fill-006.html"
        self.file.parent.mkdir(parents=True)
        self.file.write_text(SAMPLE, encoding="utf-8")

    def test_native_parent_child_inputs_only(self):
        row, = lanes_subgrid.cases(self.file)
        self.assertEqual(row["kind"], "resolved")
        self.assertEqual(row["property"], "grid-template-columns")
        self.assertEqual(row["lane_read"], "#t")
        self.assertTrue(row["context"]["lane_rows"])
        self.assertIn("grid-row:1/span 2", row["children"][0]["declarations"])
        self.assertEqual(row["children"][0]["children"][0]["min_width"], 10)
        self.assertNotIn(protocol.encode("untrusted expectation"), protocol.request(0, row))

    def test_unreviewed_script_not_replayed(self):
        with self.assertRaisesRegex(ValueError, "untrusted"):
            lanes_subgrid._sources(self.root)

    def test_missing_element_fails_closed(self):
        self.file.write_text(SAMPLE.replace('id="t"', 'id="wrong"'), encoding="utf-8")
        row, = lanes_subgrid.cases(self.file)
        self.assertEqual(row["kind"], "unsupported")

    def test_cssom_target_uses_own_profile(self):
        path = self.root / "grid-lanes/tentative/parsing/grid-subgridded-to-grid-lanes/read.html"
        path.parent.mkdir(parents=True)
        html = """
        <style>#parent {display:grid-lanes; grid-template-columns: 20px 30px}
        #target {display:grid; grid-column: 1 / 3}</style>
        <div id="parent"><div id="target"></div></div>
        <script>test_computed_value("grid-template-columns","subgrid","subgrid [] [] []");</script>
        """
        path.write_text(html, encoding="utf-8")
        row, = parsing.cases(path)
        self.assertEqual(row["context"]["grid_profile"], 2)
        self.assertEqual(row["context"]["template"], "grid-template-columns:20px 30px")
        self.assertEqual(row["children"], [{"declarations": "grid-column:1 / 3"}])
        path.write_text(html.replace('id="target">', 'id="target">content'), encoding="utf-8")
        row, = parsing.cases(path)
        self.assertEqual(row["kind"], "unsupported")
