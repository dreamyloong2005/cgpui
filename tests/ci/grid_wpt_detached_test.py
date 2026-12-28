"""Grid computed-style handles must follow removal, not just parse a stylesheet."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, parsing, protocol


SOURCE = """
<style>#child {grid-template:12px / 20px;}</style>
<div><div id="child"></div></div>
<script>
test(() => {
  let styleDeclaration = window.getComputedStyle(document.getElementById("child"));
  document.querySelector("body > div:nth-child(1)").textContent = "";
  assert_equals(styleDeclaration.gridTemplate, "");
});
</script>
"""


class DetachedTest(unittest.TestCase):
    def extract(self, source=SOURCE):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "grid-template-node-not-connected.html"
            path.write_text(source, encoding="utf8")
            result, = parsing.cases(path)
            return result

    def test_removal_is_a_native_operation_and_expectation_is_separate(self):
        case = self.extract()
        self.assertEqual(case["kind"], "detached", case)
        self.assertEqual(case["line"], 8)
        self.assertEqual(case["property"], "grid-template")
        self.assertEqual(case["declarations"], "grid-template:12px / 20px")
        self.assertEqual(case["expected"], [""])
        changed = self.extract(SOURCE.replace('gridTemplate, ""', 'gridTemplate, "other"'))
        self.assertEqual(changed["expected"], ["other"])
        self.assertEqual(protocol.request(0, case), protocol.request(0, changed))
        self.assertEqual(evaluate.compare(case, ("ok", ""), [])["status"], "passed")
        for answer in [("error", ""), ("ok", "12px / 20px"), ("ok", "none")]:
            self.assertEqual(evaluate.compare(case, answer, [])["status"], "failed")

    def test_non_equivalent_lifecycles_and_extra_assertions_do_not_run(self):
        for before, after in [('id="child"', 'id="other"'), ("<div>", "<div></div><div>"),
                              ("#child", ".child"), ("12px /", "12px; color:red; x:"),
                              ("nth-child(1)", "nth-child(2)"), ('textContent = ""', 'textContent = "x"'),
                              ("styleDeclaration.gridTemplate", "other.gridTemplate"),
                              ("</script>", "assert_true(false);</script>"),
                              ("<script>", "<script src='extra.js'></script><script>")]:
            with self.subTest(before=before):
                case = self.extract(SOURCE.replace(before, after))
                self.assertEqual(case["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
