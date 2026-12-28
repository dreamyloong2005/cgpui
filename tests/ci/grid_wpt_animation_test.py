"""Offline tests of the static adapter, independent of the downloaded corpus."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.animation import cases


class GridAnimationAdapter(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.css = Path(tmp.name) / "css"
        self.path = self.css / "css-grid/animation/test.html"
        self.path.parent.mkdir(parents=True)

    def parse(self, source):
        self.path.write_text(source, encoding="utf-8")
        return cases(self.path)

    def test_literal_progress_and_inheritance(self):
        rows = self.parse("""
        <style>.parent { grid-template-rows: 5px; }</style>
        <script>
          // test_interpolation({})
          test_interpolation({property:'grid-template-rows', from:'inherit', to:'10px'},
                             [{at:-.5, expect:'2.5px'}, {at:1.5, expect:'12.5px'}]);
        </script>""")
        self.assertEqual(rows[0]["line"], 5)
        self.assertEqual(rows[0]["declarations"], "grid-template-rows:5px")
        self.assertEqual([r["progress"] for r in rows], [-.5, 1.5])
        self.assertEqual(rows[1]["expected"], ["12.5px"])

    def test_discrete_samples_are_from_the_helper(self):
        helper = self.css / "support/interpolation-testcommon.js"
        helper.parent.mkdir()
        helper.write_text("function expectFlip(a,b,t) {return [0.49, .5, 3].map(fn);}", "utf-8")
        rows = self.parse("""<script>test_no_interpolation({
            property:'grid-column-end', from:'initial', to:'4'
        });</script>""")
        self.assertEqual([r["progress"] for r in rows], [.49, .5, 3])
        self.assertEqual([r["expected"] for r in rows], [["auto"], ["4"], ["4"]])

    def test_draft_uses_pinned_helper_and_lane_grammar(self):
        self.path = self.css / "css-grid/grid-lanes/animation/test.html"
        self.path.parent.mkdir(parents=True)
        helper = self.css / "support/interpolation-testcommon.js"
        helper.parent.mkdir()
        helper.write_text("function expectFlip(a,b,t) {return [.25, .5].map(fn);}", "utf-8")
        rows = self.parse("""<script>test_no_interpolation({
            property:'fit-tolerance', from:'normal', to:'infinite'
        });</script>""")
        self.assertEqual([r["expected"] for r in rows], [["normal"], ["infinite"]])
        self.assertEqual([r["context"]["grid_profile"] for r in rows], [1, 1])

    def test_composition_is_passed_to_the_native_runner(self):
        row, = self.parse("""<script>test_composition({
            property:'grid-template-columns', underlying:'5px', addFrom:'10px',
            replaceTo:'20px'
        }, [{at:0.5, expect:'17.5px'}]);</script>""")
        self.assertTrue(row["add_from"])
        self.assertFalse(row["add_to"])
        self.assertEqual(row["underlying"], "grid-template-columns:5px")
        self.assertEqual(row["declarations"], "grid-template-columns:10px")
        self.assertEqual(row["to"], "grid-template-columns:20px")

    def test_updated_neutral_values(self):
        rows = self.parse("""<script>test(() => {
            item.style.gridTemplateRows = '10px';
            const anim = item.animate([{}, {gridTemplateRows:'50px'}], 200);
            anim.pause();
            anim.currentTime = 50;
            assert_equals(getComputedStyle(item).gridTemplateRows, '20px');
            item.style.gridTemplateRows = '30px';
            assert_equals(getComputedStyle(item).gridTemplateRows, '35px');
        }, 'neutral row');</script>""")
        self.assertEqual([r["progress"] for r in rows], [.25, .25])
        self.assertEqual(rows[1]["declarations"], "grid-template-rows:30px")
        self.assertEqual(rows[1]["expected"], ["35px"])

    def test_unknown_or_dynamic_input_is_not_counted(self):
        for script in ("test_interpolation(fetch('/x'), [])",
                       "if (false) test_no_interpolation({})",
                       "requestAnimationFrame(() => {})",
                       "test_composition({}, {})",
                       "test_interpolation({property:'x',from:'x',to:'x'}, [{at:1e999,expect:'x'}])"):
            with self.subTest(script=script):
                row, = self.parse(f"<script>{script}</script>")
                self.assertEqual(row["kind"], "unsupported")
                self.assertTrue(row["reason"])


if __name__ == "__main__":
    unittest.main()
