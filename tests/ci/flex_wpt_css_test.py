"""Flex CSS declarations and animations are native adapter requests, not JS execution."""
from collections import Counter
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.css_cases import collect, handles
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.evaluate import compare


class FlexCssTest(unittest.TestCase):
    def extract(self, source, directory="parsing"):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / directory / "fixture.html"
            path.parent.mkdir()
            path.write_text(source, encoding="utf-8")
            return collect(path)

    def test_request_does_not_depend_on_expected(self):
        page = '<script>test_computed_value("flex", "1", "{}");</script>'
        a, = self.extract(page.format("1 1 0%"))
        b, = self.extract(page.format("2 1 100%"))
        self.assertEqual(a["request"], b["request"])
        self.assertNotEqual(a["expected"], b["expected"])

    def test_no_untranslated_assertions_are_silently_dropped(self):
        rows = self.extract("""
          <script>test_valid_value("flex", "1", "1 1 0%");
          test_bad("flex", "3");
          test_valid_value("flex", document.cookie);
          test(() => { assert_true(false); });</script>""")
        self.assertEqual([r["kind"] for r in rows], ["css"] + ["unsupported"] * 3)
        self.assertTrue(all(r["reason"] for r in rows[1:]))

    def test_shorthand_has_expansion_and_unrelated_longhand_check(self):
        rows = self.extract("""<script>test_shorthand_value("flex-flow","wrap",
          {"flex-wrap":"wrap", "flex-direction":"row"});</script>""")
        self.assertEqual([r["expected"] for r in rows],
                         ["ok:row", "ok:wrap", "ok:flex-direction flex-wrap"])
        self.assertTrue(rows[0]["request"].startswith("roundtrip "))

    def test_animation_includes_neutral_value_and_all_samples(self):
        rows = self.extract("""<style>.target { flex-basis:3% }</style><script>
          test_interpolation({property:"flex-basis", from: neutralKeyframe, to:"5%"},
          [{at: 0, expect:"3%"}, {at: 0.5, expect:"4%"}]);</script>""", "animation")
        self.assertEqual([r["expected"] for r in rows], ["ok:3%", "ok:4%"])
        self.assertTrue(all("3%".encode().hex() in r["request"] for r in rows))

    def test_cascade_contains_ancestor_and_invalid_declaration(self):
        row, = self.extract("""<style>html{order:2}body{order:inherit;align-self:bad}</style>
          <script>test(function(){var body = document.body;
          assert_equals(getComputedStyle(body).getPropertyValue("order"), "2");});</script>""",
                            "getcomputedstyle")
        self.assertEqual(row["expected"], "ok:2")
        self.assertEqual([bytes.fromhex(x).decode() for x in row["request"].split()[4:]],
                         ["order:2", "order:inherit;align-self:bad"])

    def test_pinned_css_counts_if_fetched(self):
        root = CACHE / "upstream/css/css-flexbox"
        if not root.is_dir():
            self.skipTest("no pinned corpus")
        paths = [p for p in root.rglob("*.html") if handles(p)]
        self.assertEqual(len(paths), 125)
        counts = Counter()
        for p in paths:
            for row in collect(p):
                self.assertEqual(row["kind"], "css", (p, row))
                counts[p.parent.name] += 1
        self.assertEqual(counts, {"parsing": 405, "getcomputedstyle": 119, "animation": 196,
                                  "balance": 64, "css-flexbox": 65})

    def test_first_letter_negative_assertion_requires_a_successful_native_query(self):
        row = dict(kind="css", expected="ok:2", negate=True)
        for verdict in [("ok", "ok:2"), ("ok", "invalid"), ("ok", "ok:"), ("error", "no CSS")]:
            self.assertEqual(compare(row, [verdict])["status"], "failed")
        self.assertEqual(compare(row, [("ok", "ok:0")])["status"], "passed")


if __name__ == "__main__":
    unittest.main()
