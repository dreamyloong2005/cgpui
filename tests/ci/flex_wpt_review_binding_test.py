"""Review decisions require a matching, newly captured set of native observations."""
import copy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import review_binding, corpus, report, review_form, review_packets


class ReviewBinding(unittest.TestCase):
    def setUp(self):
        self.files = {"a": dict(type="visual", urls=["/a"]), "b": dict(type="manual", urls=["/b"])}
        self.checks = [dict(file=k, status="unsupported", review=dict(human_verdict=None),
                            evidence=dict(sha256=k * 64, href=k+".html#case-1")) for k in self.files]
        self.stamp = dict(head="1234", inputs_sha256="0"*64)
        self.sheet = review_binding.sheet(self.checks, self.stamp)
        self.sheet["reviewer"] = "test"
        self.first, self.second = self.sheet["decisions"]

    def test_no_default_success_and_partial_verdict(self):
        self.assertIsNone(self.first["verdict"])
        self.first.update(verdict="passed", note="independently inspected")
        review_binding.apply(self.checks, self.stamp, self.sheet)
        self.assertEqual(self.checks[0]["review"]["human_verdict"], "passed")
        self.assertIsNone(self.checks[1]["review"]["human_verdict"])
        summary = report.summarize(self.files, self.files, self.checks, "*", "all", False)
        self.assertFalse(summary["full_inventory_accepted"])
        self.assertEqual(summary["urls"], {"passed": 1, "unsupported": 1})

    def test_reject_wrong_or_duplicate_identity_changed_inputs_incomplete_evidence_and_empty_notes(self):
        self.first.update(verdict="passed", note="inspected")
        original = copy.deepcopy(self.checks)
        for field, value in [("file", "a"), ("sha256", "d"*64), ("verdict", True),
                             ("href", "unrelated.html"), ("verdict", "passed")]:
            sheet = copy.deepcopy(self.sheet)
            sheet["decisions"][1][field] = value
            with self.assertRaises(ValueError, msg=field):
                review_binding.apply(self.checks, self.stamp, sheet)
            self.assertEqual(self.checks, original)
        for changed in [dict(reviewer=" "), dict(revision=corpus.REV+"x"), dict(decisions=[self.first]),
                        dict(workspace=dict(self.stamp, inputs_sha256="a"*64))]:
            with self.assertRaises(ValueError):
                review_binding.apply(self.checks, self.stamp, dict(self.sheet, **changed))
        self.assertEqual(self.checks, original)

    def test_cannot_reclassify_a_failed_automatic_case(self):
        self.checks[0]["status"] = "failed"
        self.first.update(verdict="passed", note="inspected")
        with self.assertRaises(ValueError):
            review_binding.apply(self.checks, self.stamp, self.sheet)
        self.assertEqual(self.checks[0]["status"], "failed")

    def test_failed_review_has_a_reason_and_identity(self):
        self.second.update(verdict="failed", note="red pixels")
        review_binding.apply(self.checks, self.stamp, self.sheet)
        self.assertEqual(self.checks[1]["reason"], "red pixels")
        self.assertEqual(self.checks[1]["status"], "failed")
        self.assertEqual(self.checks[1]["review"]["reviewer"], "test")

    def test_form_is_blank_and_escapes_titles(self):
        sheet = review_binding.sheet(self.checks, self.stamp)
        sheet["decisions"][0]["file"] = "</script><script>test()</script>"
        page = review_form.html(sheet)
        self.assertNotIn("</script><script>test()", page)
        self.assertNotIn(" selected", page)
        self.assertEqual(page.count('<option value="">'), 2)
        self.assertEqual(page.count('href="a.html#case-1"'), 1)

    def test_evidence_cannot_overwrite_wpt_or_be_overwritten_by_report(self):
        root = Path.cwd() / "upstream"
        folder = root / "css/css-flexbox"
        for path, report_path in [(root / "other", None), (root.parent, None),
                                  (root.parent / "example", root.parent / "example" / "visual.json")]:
            with self.assertRaises(ValueError):
                review_packets.validate(path, folder, report_path)

    def test_link_rejects_a_second_native_layout_that_changed(self):
        with tempfile.TemporaryDirectory() as d:
            target = Path(d) / "visual.json"
            target.write_bytes(b"{}")
            base = dict(self.checks[0], kind="visual", actual=[[1]])
            with self.assertRaises(ValueError):
                review_packets._link(target, ["<html>"], {"a": base}, [dict(base, actual=[[2]])])


if __name__ == "__main__":
    unittest.main()
