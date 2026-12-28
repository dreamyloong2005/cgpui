"""The gate must fail closed even when every currently adapted check passes."""
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, report


def inventory():
    return {name: dict(type="testharness", urls=["/" + name]) for name in ("a.htm", "b.xhtml")}


class GateTests(unittest.TestCase):
    def test_unadapted_and_filters(self):
        files = inventory()
        checks = [dict(file="a.htm", status="passed")]
        all_rows = report.summarize(files, files, checks, "*", "all", False)
        self.assertEqual(all_rows["urls"], dict(passed=1, unadapted=1))
        self.assertFalse(all_rows["selected_passed"])
        filtered = report.summarize(files, {"a.htm": files["a.htm"]}, checks, "a*", "all", False)
        self.assertTrue(filtered["selected_passed"])
        self.assertFalse(filtered["full_inventory_accepted"])
        self.assertFalse(report.summarize(files, {}, [], "no-match", "all", False)["selected_passed"])

    def test_full_and_extraction(self):
        files = inventory()
        checks = [dict(file=f, status="passed") for f in files]
        def accepted(extract=False):
            return report.summarize(files, files, checks, "*", "all", extract)["full_inventory_accepted"]
        self.assertTrue(accepted())
        self.assertFalse(accepted(True))
        for state in ("unsupported", "failed", "not-run"):
            checks.append(dict(file="b.xhtml", status=state))
            self.assertFalse(accepted())
            checks.pop()

    def test_transport_ignores_expectations(self):
        source = dict(style="flex-wrap:wrap", children=[{"margin_left": "auto", "width": 30}])
        case = dict(kind="geometry", boxes=[source], expected="must-not-be-sent")
        query, = protocol.requests(case)
        self.assertNotIn("must-not-be-sent", query)
        self.assertIn("auto_margin_left 1", query)
        self.assertEqual(protocol.responses("0 ok 6162\n", 1), [("ok", "ab")])
        with self.assertRaises(ValueError):
            protocol.rectangles(source, "0 0 0 0")
        for bad in ("", "0 ok aa\n0 ok aa", "1 ok 61", "0 skip 61"):
            with self.assertRaises(ValueError):
                protocol.responses(bad, 1)

    def test_native_failures_and_invalid_values(self):
        case = dict(kind="css", request="invalid", expected="invalid", status="not-run")
        self.assertEqual(evaluate.compare(case, [("ok", "accepted")])["status"], "failed")
        self.assertEqual(evaluate.compare(case, [("error", "invalid")])["status"], "failed")
        with patch.object(protocol, "run", side_effect=subprocess.CalledProcessError(1, "test")):
            evaluate.evaluate([case])
        self.assertEqual(case["status"], "not-run")
        self.assertIn("transport", case["reason"])


if __name__ == "__main__":
    unittest.main()
