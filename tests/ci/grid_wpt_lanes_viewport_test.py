"""The upstream viewport programs can only see native measurements."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_viewport as viewport, protocol, report, wpt_replay

SAMPLE = """
<style>.grid-lanes {display:grid-lanes;grid-template-columns:2px;grid-template-rows:3px}</style>
<div class="grid-lanes"></div>
<script>
test(() => {
  const container = document.querySelector('.grid-lanes');
  assert_equals(window.getComputedStyle(container).getPropertyValue('grid-template-columns'), "first");
  container.style.gridLanesDirection = 'row';
  assert_equals(window.getComputedStyle(container).getPropertyValue('grid-template-rows'), "second");
});
</script>"""


class LaneViewportTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name) / "css/css-grid"
        self.name = viewport.DIRECTION
        self.path = self.grid / self.name
        self.path.parent.mkdir(parents=True)
        self.path.write_bytes(SAMPLE.encode())
        self.enterContext(patch.dict(viewport.DIGESTS, {self.name: sha256(SAMPLE.encode()).hexdigest()}))
        self.row, = viewport.cases(self.path, self.name)
        self.row.update(file=self.name, status="passed", actual="first\x1esecond")

    def test_separate_measurements_and_oracle(self):
        wire = protocol.request(0, self.row)
        self.assertNotIn(protocol.encode(self.row["expected"][0]), wire)
        self.assertIn(protocol.encode("grid-lanes-direction:row"), wire)
        self.assertEqual(self.row["phases"], 2)
        self.assertIn("grid-template-rows:3px", self.row["declarations"])

    def test_review_required_at_extraction_and_replay(self):
        self.path.write_bytes((SAMPLE + "<script></script>").encode())
        with self.assertRaisesRegex(ValueError, "untrusted"):
            viewport.cases(self.path, self.name)
        with self.assertRaisesRegex(ValueError, "untrusted"):
            viewport.verify(self.grid, [self.row], "browser")

    def test_missing_dependencies_cannot_pass(self):
        for browser, actual in [(None, True), ("browser", False)]:
            c = dict(self.row)
            if not actual:
                del c["actual"]
            viewport.verify(self.grid, [c], browser)
            self.assertEqual(c["status"], "unsupported")

    @patch.object(wpt_replay, "_script", return_value="")
    def test_replay_must_agree(self, _):
        for status, failures in [("passed", [[0, "mismatch"]]), ("failed", [])]:
            result = dict(status=0, count=1, read=1, failures=failures)
            row = dict(self.row, status=status)
            with patch.object(wpt_replay, "execute", return_value=result):
                viewport.verify(self.grid, [row], "browser")
            self.assertEqual(row["status"], "failed")
            self.assertIn("disagrees", row["error"])
            self.assertNotEqual(status, row["viewport_replay"])

    def test_replay_summary(self):
        cases = [dict(self.row, viewport_replay="passed"),
                 dict(self.row, status="failed", scrollbar_assertions=4, scrollbar_failures=[[2, "bad"]])]
        summary = report.summarize({}, cases, "all", "*", False)
        self.assertEqual(summary["viewport_replay"], {"passed": 1})
        self.assertEqual((summary["scrollbar_assertions"], summary["scrollbar_failures"]), (4, 1))
