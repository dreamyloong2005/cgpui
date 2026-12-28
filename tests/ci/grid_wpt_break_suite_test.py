"""Exercise the serial supplemental coordinator without invoking native builds."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
from subprocess import CompletedProcess
import sys
import unittest
from unittest.mock import patch

DEV = Path(__file__).resolve().parents[2] / "scripts/dev"
sys.path.insert(0, str(DEV))
import grid_break_suite as suite


def report(name):
    cases = [dict(id=n, differing_pixels=0, rects=[[1, 2]]) for n in suite.import_module(name).PIN]
    if name == "grid_margin_break_wpt":
        cases[0]["tentative"] = True
    return dict(revision=suite.common.corpus.REV, supplemental=True, passed=True, cases=cases)


def child(name):
    return CompletedProcess([], 0, json.dumps(report(name)), "build log")


class BreakSuite(unittest.TestCase):
    def cli(self, overrides=None):
        args = ["--wpt-root", "tree with spaces", "--fixtures", "local"]
        calls = []

        def adapter(command, **kw):
            exe, flag, script, *options = command
            self.assertEqual((exe, flag, options), (sys.executable, "-B", args))
            self.assertTrue(kw["capture_output"])
            self.assertEqual(Path(script).resolve().parent, DEV)
            name = Path(script).stem
            calls.append(name)
            if name in (overrides or {}):
                return overrides[name]
            return child(name)

        with (patch.object(suite.subprocess, "run", side_effect=adapter),
              patch.object(sys, "argv", ["suite", *args]), redirect_stderr(StringIO()), redirect_stdout(StringIO()) as out):
            code = suite.main()
        self.assertEqual(calls, list(suite.REGISTRY))
        data = json.loads(out.getvalue())
        self.assertEqual(code, 0 if data["passed"] else 1)
        return data

    def test_independent_complete_inventory(self):
        for path in [DEV / "grid_wpt.py", *(DEV / "grid_wpt_support").glob("*.py"), *DEV.glob("grid*break_wpt.py")]:
            self.assertNotIn("grid_break_suite", path.read_text(encoding="utf-8"))
        self.assertEqual(set(suite.REGISTRY), {p.stem for p in DEV.glob("grid*break_wpt.py")})
        self.assertLessEqual(len(Path(suite.__file__).read_text(encoding="utf-8").splitlines()), 160)
        data = self.cli()
        self.assertIs(data["passed"], True)
        self.assertIs(data["supplemental"], True)
        self.assertEqual(data["schema_version"], 1)
        self.assertEqual(data["counts"], dict(modules=16, expected=79, reported=79, passed=79, tentative=1))
        self.assertEqual(data["tentative"], {"grid_margin_break_wpt": [27]})
        files = {"grid-item-infinite-expansion.html", "grid-item-overflow-001.html", "grid-item-skipped-fragmentainer.html",
                 "grid-item-008.html", "grid-item-009.html", "grid-item-fragmentation-027.tentative.html"}
        files.update(f"grid-item-fragmentation-{n:03}.html" for n in range(1, 49) if n not in (27, 41))
        files.update(f"grid-container-fragmentation-{n:03}.html" for n in range(1, 14))
        files.update(f"grid-item-oof-{n:03}.html" for n in range(1, 15))
        paths = []
        for name, module in data["modules"].items():
            self.assertEqual(module["cases"], report(name)["cases"])
            self.assertEqual(module["expected"], len(module["cases"]))
            for key, pin in module["pins"].items():
                self.assertEqual(pin["sha256"], suite.import_module(name).PIN[int(key)])
                self.assertIs(pin["tentative"], ".tentative." in pin["source"])
                paths.append(pin["source"])
        self.assertCountEqual(paths, ["css/css-break/grid/" + name for name in files])

    def test_failures_keep_native_diagnostics_and_later_results(self):
        failed = report("grid_break_wpt")
        failed["cases"][0]["error"] = "moved"
        failed["cases"][1]["differing_pixels"] = 1
        failed["passed"] = False
        data = self.cli({"grid_break_wpt": CompletedProcess([], 1, json.dumps(failed), "native log"),
                         "grid_avoid_break_wpt": CompletedProcess([], 3, "interrupted\n", "build failed\n")})
        self.assertIs(data["passed"], False)
        self.assertEqual(data["counts"]["reported"], 75)
        self.assertEqual(data["counts"]["passed"], 73)
        first = data["modules"]["grid_break_wpt"]
        self.assertEqual(first["cases"], failed["cases"])
        self.assertEqual((first["stdout"], first["stderr"]), (json.dumps(failed), "native log"))
        second = data["modules"]["grid_avoid_break_wpt"]
        self.assertEqual((second["returncode"], second["stdout"], second["stderr"]), (3, "interrupted\n", "build failed\n"))
        self.assertTrue(data["modules"]["grid_wrap_break_wpt"]["passed"])

    def test_green_exit_and_top_level_flag_do_not_hide_invalid_cases(self):
        name = "grid_break_wpt"
        data = report(name)
        first, *rest = data["cases"]
        for change in (dict(cases=rest), dict(cases=rest + [rest[0]]), dict(cases=[]),
                       dict(revision="other"), dict(supplemental=1), dict(passed=1), dict(error="failed"),
                       *(dict(cases=[dict(first, **patches), *rest]) for patches in
                         (dict(id=True), dict(id=-1), dict(tentative=True), dict(differing_pixels=False),
                          dict(differing_pixels=1), dict(differing_pixels=None), dict(error="bad geometry")))):
            bad = json.dumps(dict(data, **change))
            with patch.object(suite.subprocess, "run", return_value=CompletedProcess([], 0, bad, "trace")):
                result = suite.run(name, [])
            self.assertIs(result["passed"], False)
            self.assertEqual(result["stdout"], bad)
            self.assertEqual(result["stderr"], "trace")

    def test_tentative_marker_and_exit_code_are_required(self):
        name = "grid_margin_break_wpt"
        data = report(name)
        del data["cases"][0]["tentative"]
        broken = child("grid_column_break_wpt")
        broken.returncode = 1
        result = self.cli({name: CompletedProcess([], 0, json.dumps(data), ""), "grid_column_break_wpt": broken})
        self.assertFalse(result["passed"])
        self.assertIn("tentative", result["modules"][name]["error"])
        self.assertFalse(result["modules"]["grid_column_break_wpt"]["passed"])

    def test_wrong_registry_count_and_distinct_fixture_requirements(self):
        mod = suite.import_module("grid_parallel_break_wpt")
        with patch.object(mod, "PIN", {1: mod.PIN[1]}), patch.object(suite.subprocess, "run") as run:
            self.assertFalse(suite.run(mod.__name__, [])["passed"])
            run.assert_not_called()
        for mapping in (mod.PIN, mod.FILES):
            with patch.dict(mapping, {2: mapping[1]}):
                result = self.cli()
            self.assertFalse(result["passed"])
            self.assertIn("distinct", result["errors"][0])

    def test_process_launch_failure_does_not_escape_json_report(self):
        with patch.object(suite.subprocess, "run", side_effect=OSError("cannot launch")):
            result = suite.run("grid_host_break_wpt", [])
        self.assertFalse(result["passed"])
        self.assertIsNone(result["returncode"])
        self.assertIn("cannot launch", result["error"])
