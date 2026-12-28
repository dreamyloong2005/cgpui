"""Native CSSOM probe extraction tests, without network or downloaded JavaScript."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.harness import cases, matches


class StaticHarnessTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def parse(self, source, name="grid-definition/fit-content-track-sizing.html"):
        path = self.root / name
        self.assertTrue(matches(path))
        path.parent.mkdir(exist_ok=True)
        path.write_text(source, encoding="utf-8")
        return cases(path)

    def test_resolved_tracks_and_intrinsic_contribution(self):
        row, = self.parse("""
        <style>.grid { display:grid; height:140px; grid-auto-rows:fit-content(20px) }</style>
        <div class="grid" id="box">
          <div style="min-height:0"><div style="height:76px"></div></div>
        </div>
        <script>
        function used(r) { return getComputedStyle(r).gridTemplateRows; }
        test(() => { assert_equals(used(box), "20px"); });
        </script>""")
        self.assertEqual(row["kind"], "resolved")
        self.assertEqual(row["property"], "grid-template-rows")
        self.assertEqual(row["expected"], ["20px"])
        self.assertEqual(row["context"]["height"], 140)
        child, = row["children"]
        self.assertEqual(child["line_height"], 76)
        self.assertEqual(child["min_height"], 0)
        self.assertNotIn("height", child)

    def test_zoom_keeps_local_values_and_rejects_mixed_descendant_zoom(self):
        snippet = """
        <div id="box" style="display:grid;zoom:2;grid-template-columns:fit-content(40px)">
          <div style="width:32px"></div>
        </div>
        <script>test(() => {
          assert_equals(getComputedStyle(box).gridTemplateColumns, "32px");
        });</script>"""
        row, = self.parse(snippet)
        self.assertEqual(row["kind"], "zoomed")
        self.assertEqual(row["context"]["uniform_zoom"], 2)
        self.assertEqual(row["children"][0]["width"], 32)
        self.assertEqual(row["expected"], ["32px"])
        child, = self.parse(snippet.replace("width:32px", "width:32px;zoom:1.5"))
        self.assertEqual(child["kind"], "unsupported")

    def test_record_mutations_on_each_snapshot(self):
        before, after = self.parse("""
        <div id="panel" style="display:grid; grid-column-gap:7px"></div>
        <script>
        var grid = document.getElementById("panel");
        test(() => {assert_equals(window.getComputedStyle(grid)["grid-column-gap"], "7px");});
        grid.style.grid = "40px / 14px";
        test(() => {assert_equals(getComputedStyle(grid).gridTemplateColumns, "14px");});
        </script>""")
        self.assertEqual(before["kind"], "computed")
        self.assertNotIn("grid:40px", before["declarations"])
        self.assertIn("grid-column-gap:7px", after["declarations"])
        self.assertIn("grid:40px / 14px", after["declarations"])

    def test_subgrid_without_parent_uses_resolved_query(self):
        row, = self.parse("""
        <div id="target" style="display:grid"></div>
        <script>test_computed_value("grid-template-columns","subgrid [x]","none");</script>
        """, "subgrid/grid-template-computed-invalid-subgrid.html")
        self.assertEqual(row["kind"], "resolved")
        self.assertEqual(row["expected"], ["none"])

    def test_offsets_preserve_document_order(self):
        row, = self.parse("""
        <div id="grid" style="display:grid;grid-template-rows:12px 10px">
          <div></div><div id="item"></div>
        </div>
        <script>test(() => { assert_equals(item.offsetTop - grid.offsetTop, 12); });</script>
        """)
        check, = row["checks"]
        self.assertEqual(check["key"], "y")
        self.assertEqual(check["index"], 2)
        self.assertEqual(check["value"], 12)

    def test_skip_unknown_conditions_and_styles(self):
        for prefix, style in (("if (false)", ""), ("", "zoom:-2"), ("", "width:3vw")):
            with self.subTest(prefix=prefix, style=style):
                row, = self.parse(f"""
                <div id="grid" style="display:grid;{style}"></div>
                <script>{prefix} test(() => {{
                  assert_equals(getComputedStyle(grid).gridTemplateRows,"none");
                }});</script>""")
                self.assertEqual(row["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
