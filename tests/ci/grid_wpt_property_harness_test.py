"""Regression tests for the legacy Grid CSS property-index WPT."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import harness, harness_properties, protocol

DOCUMENT = """
<link rel=stylesheet href=/fonts/ahem.css>
<style>#container {width:450px;height:200px}
       #myDiv {font:30px/1 Ahem;justify-content:start;align-content:start}</style>
<div id=container><div id=myDiv><div>A B</div><div>CC</div></div></div>
<script>
setup({explicit_done:true});
document.fonts.ready.then(()=>{
  var myDiv=document.getElementById('myDiv')
  test(function(){
    myDiv.style.display='grid'
    assert_equals(myDiv.style.display,'grid','getter')
  },'display')
  void function(data){loop}({
    'grid-template-columns':{
      initial:'90px',
      'two':['50% 1fr','225px 225px']
    },
    'grid-template':{
      initial:'30px / 225px 225px',
      'reset':['','30px 30px / 90px'],
    },
    'grid-auto-flow':{'dense':['dense','dense']}
  })
  done();
});
</script>"""


class PropertyHarnessTest(unittest.TestCase):
    def cases(self, document=DOCUMENT):
        with tempfile.TemporaryDirectory() as tmp, patch.object(
                harness_properties, "LOOP", sha256(b"loop").hexdigest()):
            path = Path(tmp) / "css-grid" / "grid-layout-properties.html"
            path.parent.mkdir()
            path.write_text(document, encoding="utf-8")
            self.assertTrue(harness.matches(path))
            return harness.cases(path)

    def test_all_assertions_and_live_assignments(self):
        rows = self.cases()
        self.assertEqual(len(rows), 1 + 3 + 2 + 3 * 3)
        self.assertEqual([r["kind"] for r in rows[:6]],
                         ["specified", "property", "resolved", "property", "specified", "resolved"])
        self.assertEqual(rows[1]["expected"], ["present"])
        implicit, two, shorthand, reset = [r for r in rows if r["kind"] == "resolved"]
        self.assertEqual(implicit["context"]["width"], 450)
        self.assertEqual(implicit["children"][0]["min_content"], 30)
        self.assertEqual(implicit["children"][0]["max_content"], 90)
        self.assertEqual(two["property"], "grid-template-columns")
        self.assertEqual(shorthand["property"], "grid-template")
        self.assertIn("grid-template-columns:50% 1fr", shorthand["declarations"])
        self.assertNotIn("grid-template", reset["declarations"])
        self.assertEqual(rows[-1]["kind"], "computed")

    def test_expectations_never_reach_native_layout(self):
        source = self.cases()
        changed = self.cases(DOCUMENT.replace("225px 225px", "unexpected"))
        self.assertNotEqual(source, changed)
        wire = lambda rows: [protocol.request(i, row) for i, row in enumerate(rows)]
        self.assertEqual(wire(source), wire(changed))

    def test_reject_changed_control_flow_and_dynamic_input(self):
        for bad in (DOCUMENT.replace("loop", "new loop"),
                    DOCUMENT.replace("done();", "done();assert_true(false);"),
                    DOCUMENT.replace("'50% 1fr'", "getter()"),
                    DOCUMENT.replace("initial:'90px'", "initial:'90px',initial:'0px'"),
                    DOCUMENT.replace("A B", "<div>A B</div>")):
            row, = self.cases(bad)
            self.assertEqual(row["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
