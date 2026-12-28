"""Grid 1/2 is a second verdict over the same strict results, not an allowlist."""
from copy import deepcopy
from hashlib import sha256
from io import StringIO
from pathlib import Path
import json
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import definition_replay, grid_1_2, report, track_proof


def paired():
    name = "grid-definition/grid-template-columns-rows-resolved-values-001"
    shared = dict(track_inputs=["g", "60px", ""], declarations="display:grid", children=[{"width": 40}])
    ordinary = [dict(shared, kind="assigned", to="grid-template-columns:60px", underlying="resolved",
                     property="grid-template-" + axis, actual=value, expected=[value], id=index,
                     file=name + ".html", line=1, status="passed")
                for index, (axis, value) in enumerate([("columns", "60px 20px"), ("rows", "10px")])]
    tentative = [dict(shared, declarations="display:grid;grid-template-columns:60px", kind="resolved",
                      property=o["property"], actual=o["actual"], expected=[value], id=o["id"]+2,
                      file=name+".tentative.html", line=3, status="failed")
                 for o, value in zip(ordinary, ("60px", "none"))]
    ordinary[0].update(definition_replay="passed", definition_check_ids=[0, 1])
    tentative[0].update(definition_replay="failed", definition_check_ids=[2, 3])
    definition_replay.conflicts({o[0]["file"]: o for o in (ordinary, tentative)})
    return ordinary + tentative


class Grid12Test(unittest.TestCase):
    def test_both_axes_need_paired_native_results_and_replay(self):
        cases = paired()
        self.assertEqual(set(track_proof.verify(None, cases)), {2, 3})
        for index, change in [(0, {"status": "failed"}), (0, {"definition_replay": "failed"}),
                              (2, {"definition_check_ids": [2]}), (2, {"error": "bad trace"}),
                              (2, {"children": []}), (2, {"property": "grid-template-rows"}),
                              (2, {"actual": "60px 21px"}), (2, {"expected": ["60px", "60px 20px"]}),
                              (2, {"expected": ["61px"]}), (2, {"file": "other.tentative.html"}),
                              (2, {"paired_track_read": {"id": 0, "consistent": False}})]:
            with self.subTest(index=index, change=change):
                altered = deepcopy(cases)
                altered[index].update(change)
                self.assertNotIn(2, track_proof.verify(None, altered))

    def audit(self, cases, complete=True):
        files = {c["file"]: dict(selected=True, type="testharness", level3=c["file"].startswith("grid-lanes/"),
                                 tentative=".tentative." in c["file"]) for c in cases}
        grid_wpt.finish(files, cases)
        summary = report.summarize(files, cases, "all", "*", False)
        original = deepcopy((files, cases, summary))
        with patch.object(grid_1_2, "coverage_errors", return_value=[] if complete else ["incomplete"]):
            review = grid_1_2.assess(None, files, cases, summary)
        self.assertEqual(original, (files, cases, summary))
        self.assertFalse(summary["full_inventory_accepted"])
        return review

    def test_separate_verdict_and_mixed_file(self):
        cases = paired()
        cases.append(dict(file="grid-lanes/a.html", id=4, line=1, kind="resolved", property="lanes",
                          actual="10px", expected=["20px"], status="failed"))
        result = self.audit(cases)
        self.assertTrue(result["summary"]["accepted"])
        self.assertEqual([x["id"] for x in result["draft_differences"]], [4])
        self.assertEqual([x["id"] for x in result["conflicts"]], [2, 3])
        self.assertFalse(self.audit(cases, False)["summary"]["accepted"])
        cases.append(dict(cases[2], id=5, kind="valid", status="failed"))
        result = self.audit(cases)
        self.assertFalse(result["summary"]["accepted"])
        self.assertEqual(result["summary"]["blocking_files"], 1)
        self.assertEqual([x["id"] for x in result["blockers"]], [5])
        self.assertEqual(len(result["conflicts"]), 2)

    def test_draft_execution_failure_is_not_a_draft_difference(self):
        for update in [dict(error="bad reference"), dict(native_error=True), dict(status="unsupported", reason="x"),
                       dict(status="not-run"), dict(status="failed"), dict(kind="crash", actual="bad")]:
            cases = paired() + [dict(dict(file="grid-lanes/a.html", id=4, line=1, kind="resolved",
                                          expected=[], status="failed"), **update)]
            self.assertFalse(self.audit(cases)["summary"]["accepted"])

    def test_pin_catches_missing_cases_and_wrong_scope(self):
        files = {"a": dict(selected=True, type="testharness", manifest_type="testharness",
                           status="adapted", level3=False, tentative=False)}
        cases = [dict(file="a", id=0, line=1, kind="valid", status="passed")]
        summary = report.summarize(files, cases, "all", "*", False)
        self.assertTrue(grid_1_2.coverage_errors(files, cases, summary))
        for change in (dict(extraction_only=True), dict(suite="harness"), dict(filter="a")):
            self.assertIn("not a full run", grid_1_2.coverage_errors(files, cases, summary | change))
        self.assertNotEqual(grid_1_2.fingerprint(files, cases), grid_1_2.fingerprint(files, []))
        before = grid_1_2.fingerprint(files, cases)
        files["a"]["level3"] = True
        self.assertNotEqual(before, grid_1_2.fingerprint(files, cases))

    def test_grid_1_2_cli_rejects_partial_selections(self):
        for arg in (["--extract-only"], ["--filter", "a"], ["--suite", "geometry"]):
            with patch.object(sys, "argv", ["grid_wpt.py", "--acceptance", "grid-1-2", *arg]), \
                    patch("sys.stderr"), patch.object(grid_wpt.corpus, "checkout") as checkout, \
                    self.assertRaises(SystemExit) as error:
                grid_wpt.main()
            self.assertEqual(error.exception.code, 2)
            checkout.assert_not_called()

    def test_companion_report_preserves_raw_strict_verdict(self):
        cases = paired()
        review = self.audit(cases)
        with tempfile.TemporaryDirectory() as d, patch("builtins.print"):
            path = Path(d) / "report.json"
            report.write(path, {}, cases, {"full_inventory_accepted": False}, review)
            raw = json.loads(path.read_bytes())
            side = json.loads((path.parent / "report.grid-1-2.json").read_bytes())
            self.assertEqual(raw["cases"], cases)
            self.assertFalse(raw["summary"]["full_inventory_accepted"])
            self.assertTrue(side["summary"]["accepted"])
            self.assertEqual(raw["summary"]["grid_1_2"], side["summary"])
            self.assertEqual(side["conflicts"][1]["id"], 3)
            self.assertEqual(side["raw_sha256"], sha256(path.read_bytes()).hexdigest())

    def test_companion_never_attests_another_run_after_publication(self):
        cases = paired()
        review = self.audit(cases)
        with tempfile.TemporaryDirectory() as d, patch("builtins.print"):
            path = Path(d) / "report.json"
            replace = Path.replace
            published = []

            def concurrent_replace(source, target):
                result = replace(source, target)
                if target == path:
                    published.append(path.read_bytes())
                    path.write_bytes(b'{"summary": {"other": true}}')
                return result

            with patch.object(Path, "replace", concurrent_replace):
                report.write(path, {}, cases, {"full_inventory_accepted": False}, review)
            side = json.loads((path.parent / "report.grid-1-2.json").read_bytes())
            self.assertEqual(side["raw_sha256"], sha256(published[0]).hexdigest())
            self.assertNotEqual(side["raw_sha256"], sha256(path.read_bytes()).hexdigest())

    def test_cli_does_not_bury_blockers_under_explained_failures(self):
        cases = paired()
        for i in range(10):
            cases.append(dict(cases[2], id=len(cases), file=f"grid-lanes/{i}.html"))
        cases.append(dict(file="last.html", id=len(cases), line=21, status="failed", kind="reftest",
                          first_difference={"x": 5}, differing_pixels=528))
        cases.append(dict(file="unknown.html", id=len(cases), line=22, status="unsupported",
                          kind="unsupported", reason="no adapter"))
        review = self.audit(cases, complete=False)
        review["unadapted"].append("absent.html")
        with tempfile.TemporaryDirectory() as d, patch("sys.stdout", new_callable=StringIO) as out:
            path = Path(d) / "report.json"
            report.write(path, {}, cases, {"full_inventory_accepted": False}, review)
            tail = out.getvalue().split(f"Report: {path}")[-1]
            self.assertIn("Grid 1/2 rejected", tail)
            self.assertIn("Coverage error: incomplete", tail)
            self.assertIn("Unadapted: absent.html", tail)
            self.assertIn("last.html:21", tail)
            self.assertIn("528 differing pixels", tail)
            self.assertIn("unknown.html:22", tail)
            self.assertIn("no adapter", tail)
            self.assertNotIn("grid-lanes/0.html", tail)
            self.assertEqual(json.loads(path.read_bytes())["cases"], cases)

    def test_strict_and_grid_1_2_cli_keep_separate_verdicts(self):
        cases = paired()
        review = self.audit(cases)
        summary = dict(clean=False, full_inventory_accepted=False, suite="all", filter="*", extraction_only=False)
        with tempfile.TemporaryDirectory() as d, patch("sys.stdout", new_callable=StringIO) as out:
            path = Path(d) / "report.json"
            report.write(path, {}, cases, summary)
            self.assertIn("resolved: expected ['60px'], got 60px 20px", out.getvalue())
            self.assertNotIn("Grid 1/2 accepted", out.getvalue())
            self.assertEqual(report.exit_code(summary), 1)
            report.write(path, {}, cases, summary, review)
            self.assertIn("Grid 1/2 accepted", out.getvalue())
            self.assertEqual(report.exit_code(summary, review), 0)
            self.assertEqual(report.exit_code(summary, self.audit(cases, False)), 1)

    def test_strict_and_inventory_exit_codes(self):
        incomplete = dict(clean=True, full_inventory_accepted=False, suite="all", filter="*", extraction_only=False)
        self.assertEqual(report.exit_code(incomplete), 1)
        self.assertEqual(report.exit_code(incomplete | dict(full_inventory_accepted=True)), 0)
        self.assertEqual(report.exit_code(incomplete | dict(suite="parsing")), 0)
        self.assertEqual(report.exit_code(incomplete | dict(filter="a*")), 0)
        inventory = incomplete | dict(clean=False, extraction_only=True)
        self.assertEqual(report.exit_code(inventory | dict(selected_files=0)), 2)
        self.assertEqual(report.exit_code(inventory | dict(selected_files=1)), 0)


if __name__ == "__main__":
    unittest.main()
