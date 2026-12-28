"""Keep the fragmented inline reframe trigger intact, including whitespace-only text."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, crash, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Fragmented(unittest.TestCase):
    name = "crashtests/fragmented-anon-box-remove.html"

    def case(self, change=None):
        source = (corpus.CACHE / "upstream" / corpus.FLEX / self.name).read_text(encoding="utf-8")
        if change:
            self.assertIn(change[0], source)
            source = source.replace(*change)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / self.name
            path.parent.mkdir()
            path.write_text(source, encoding="utf-8")
            row = dict(type="crashtest", references=[], urls=["/css/css-flexbox/" + self.name])
            case, = crash.collect(path, row)
            return case

    def test_preserved_runs_and_actual_continuation_counts(self):
        case = self.case()
        query, = protocol.requests(case)
        self.assertIn("@fragment display:-webkit-box 0 1vh pre 0a2020 img no-source no-alt 0a", query)
        self.assertTrue(query.endswith("DOMContentLoaded add-alt -"))
        trace = case["expected"][0] + "|"
        self.assertEqual(crash.compare(case, [trace + "6 4 6 4"])["status"], "passed")
        for invalid in ["", "6 4", "1 0 1 0", "4 0 6 2", "4 1 6 0", "4 4 6 2", "4 1 6 8"]:
            self.assertEqual(crash.compare(case, [trace + invalid])["status"], "failed")
        self.assertEqual(crash.compare(case, [trace.replace("reconstruct ", "") + "6 4 6 4"])["status"], "failed")

    def test_static_width_or_suppressed_attribute_addition_is_not_the_wpt(self):
        for change in [("columns: 0", "column-count: 0"), ("height: 1vh", "height: 100%"),
                       ("-webkit-box", "flex"), ("DOMContentLoaded", "load"), ('b.alt = ""', "b.alt = 'word'"),
                       ("<img ", '<img alt="" '), ("<img ", '<img src="x" '), ("\n\n  <img", "\n  <img")]:
            case = self.case(change)
            self.assertEqual(case["kind"], "unsupported", change)
            self.assertNotIn("requests", case)


if __name__ == "__main__":
    unittest.main()
