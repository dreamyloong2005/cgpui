"""Local SDK measurements must be tied to one build and actual passing tests."""

import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_matrix import checked_cases
from sdk_consumer_stage import ROOT, common_sample, inputs, relocate
from sdk_package_components import consumer_files


class ConsumerMatrix(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory(prefix="consumer matrix ")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()

    def test_local_archive_round_trip_and_relocation(self):
        source = self.root / "stage"
        for name in ("include/cgpui/example.hpp", "lib/archive.a", "share/consumer/main.cpp"):
            (source / name).parent.mkdir(parents=True)
            (source / name).write_bytes(b"// local\n")
        for windows in (True, False):
            receipts = []
            for run in (1, 2):
                dest = self.root / f"case-{windows}-{run}"
                dest.mkdir()
                sdk, receipt = relocate(source, dest, windows)
                self.assertNotEqual(sdk, source)
                self.assertFalse((sdk / "manifest.json").exists())
                self.assertEqual(receipt["extracted_bytes"], 27)
                self.assertEqual(len(receipt["files"]), 3)
                self.assertEqual((sdk / "lib/archive.a").read_bytes(), b"// local\n")
                receipts.append(receipt)
            self.assertEqual(*receipts)

    def test_ctest_must_run_each_expected_case_once(self):
        path = self.root / "ctest.xml"
        targets = {"sdk_consumer", "sdk_observation_consumer", "sdk_dock_consumer"}
        case = '<testcase name="dock" status="run"/>'
        other = case.replace("dock", "observation")
        for part in (case, "", other, case + case, case.replace("run", "notrun"),
                     case.replace("/>", "><skipped/></testcase>"), case.replace("/>", "><failure/></testcase>")):
            path.write_text(f"<testsuite>{other}{part}</testsuite>")
            if part == case:
                self.assertEqual(checked_cases(path, targets), ["dock", "observation"])
            else:
                with self.subTest(part=part), self.assertRaises(ValueError):
                    checked_cases(path, targets)

    def test_path_control_uses_only_the_combined_installed_sample(self):
        args = SimpleNamespace(with_tools=True, with_widgets=False, with_content=False)
        common = self.root / "common"
        with self.assertRaises(ValueError):
            common_sample(self.root, common, args)
        args.with_widgets = True
        with self.assertRaises(ValueError):
            common_sample(self.root, common, args)
        args.with_content = True
        source = self.root / "share/cgpui/sdk_consumer"
        for name in consumer_files(args):
            (source / name).parent.mkdir(parents=True, exist_ok=True)
            (source / name).write_text(name)
        (source / "extra").touch()
        common_sample(self.root, common, args)
        self.assertFalse((common / "extra").exists())
        for name in consumer_files(args):
            self.assertEqual((common / name).read_text(), name)

    def test_refuse_wrong_runtime_foreign_stale_or_incomplete_build(self):
        workspace = self.root / "workspace"
        build = workspace / "target/linux/fixture"
        build.mkdir(parents=True)
        result = build / "result.json"
        manifest = workspace / "mcpp.toml"
        member = (ROOT / "packages/ui").as_posix()
        template = f'[workspace]\nmembers=["{member}"]\n[workspace.build]\ncxx_runtime="host-coupled"\n'
        manifest.write_text(template, encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "toolchain-coupled"):
            inputs(workspace, "windows")
        manifest.write_text(template.replace(member, self.root.as_posix()), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "checkout"):
            inputs(workspace, "linux")
        manifest.write_text(template, encoding="utf-8")
        pointer = {"status": "ok", "result": str(result), "finishedAt": 7}
        (workspace / "target/.last-result.json").write_text(json.dumps({"data": pointer}))
        config = dict(triple="x86_64-pc-linux-gnu", profile="release", outputDir=str(build))
        for stamp, error in ((6, "Release"), (7, "missing library")):
            data = dict(status="ok", configuration=config, finishedAt=stamp, artifacts=[])
            result.write_text(json.dumps({"data": data}))
            with self.assertRaisesRegex((ValueError, SystemExit), error):
                inputs(workspace, "linux")


if __name__ == "__main__":
    unittest.main()
