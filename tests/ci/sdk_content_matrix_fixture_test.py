"""Content-enabled SDK matrices require all eight prefixes, not just the combined one."""

from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sdk_consumer_links_fixture_test as cmake
from sdk_consumer_compare_fixture_test import HASH, SAMPLE, compare, library, matrix

CASES = {"charts": ["charts", "raster"], "markdown": ["markdown"], "raster": ["raster"],
         "notebook": ["charts", "markdown", "raster"]}


def expanded():
    report = matrix()
    report["schema_version"] = 2
    for name, source in list(report["variants"].items()):
        row = deepcopy(source)
        paths = [SAMPLE + "content/" + path for path in
                 ("CMakeLists.txt", "notes.hpp", "telemetry.hpp", *(case + ".cpp" for case in CASES))]
        for case, parts in CASES.items():
            row["tests"].append(case)
            if case in parts:
                requires = (["cgpui::raster"] if case == "charts" else []) + ["cgpui::cgpui"]
                row["components"][case] = dict(target="cgpui::" + case, package=case,
                                               library=library(case), requires=requires)
                paths.append(library(case))
            program = deepcopy(row["programs"]["sdk_observation_consumer"])
            program["links"] = [library(part) for part in parts] + program["links"]
            row["programs"]["sdk_" + case + "_consumer"] = program
        row["files"].extend(dict(path=path, size=512, sha256=HASH) for path in paths)
        row["extracted_bytes"] += 512 * len(paths)
        report["variants"]["content" if name == "base" else name + "-content"] = row
    return report


class ContentMatrix(unittest.TestCase):
    def test_compare_checks_content_even_without_widgets(self):
        report = expanded()
        other = deepcopy(report)
        other["variants"]["content"]["programs"]["sdk_notebook_consumer"]["direct_imports"].append("other.dll")
        self.assertEqual(compare(report, other)["review"], ["content/sdk_notebook_consumer"])
        for invalid in (matrix(), dict(report, schema_version=1), dict(matrix(), schema_version=2)):
            with self.assertRaises(ValueError):
                compare(report, invalid)
        del other["variants"]["widgets-content"]
        with self.assertRaises(ValueError):
            compare(report, other)

    def test_reject_equally_wrong_inventories_in_both_reports(self):
        for corruption in ("header", "requires", "order", "test"):
            report = expanded()
            row = report["variants"]["tools-content"]
            if corruption == "header":
                next(f for f in row["files"] if f["path"].endswith("/notes.hpp"))["path"] += ".bak"
            if corruption == "requires":
                row["components"]["charts"]["requires"].pop(0)
            if corruption == "order":
                row["programs"]["sdk_notebook_consumer"]["links"].reverse()
            if corruption == "test":
                row["tests"].remove("charts")
            with self.subTest(corruption=corruption), self.assertRaises(ValueError):
                compare(report, report)


class ContentLinks(cmake.LinkReplyFixture):
    def test_actual_chart_and_notebook_links_need_raster_in_order(self):
        for windows in (True, False):
            cases = self.stage(windows)
            for part, deps in CASES.items():
                name = f"sdk_{part}_consumer"
                self.entries.append(dict(name=name, jsonFile=name + ".json"))
                cases[name] = [self.lib(dep) for dep in deps] + self.base
                for archive in cases[name]:
                    (self.sdk / archive).touch()
                self.link(name, cases[name])
            self.configure()
            args = (self.build, self.sdk, self.base, True, True, True)
            self.assertEqual(cmake.audit_links(*args), cases)
            for target in ("sdk_charts_consumer", "sdk_notebook_consumer"):
                self.link(target, [p for p in cases[target] if p != self.lib("raster")])
                with self.subTest(target=target, windows=windows), self.assertRaisesRegex(ValueError, target):
                    cmake.audit_links(*args)
                self.link(target, cases[target])


if __name__ == "__main__":
    unittest.main()
