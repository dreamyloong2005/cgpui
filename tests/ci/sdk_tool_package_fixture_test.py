"""Assemble SDK layouts from real graphs with stand-in archives. No compiler."""
from contextlib import ExitStack
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/ci"))
SPEC = importlib.util.spec_from_file_location("sdk_package", ROOT / "scripts/ci/sdk-package.py")
SDK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SDK)


class MSVCRuntime(unittest.TestCase):
    def archive(self, runtime, output, *, status=0, stderr=""):
        work = Path(self.enterContext(TemporaryDirectory()))
        args = SimpleNamespace(platform="windows", runtime=runtime, build_dir=work)
        library = {"name": "test", "package": "tools"}
        (work / "bin/tools").mkdir(parents=True)
        (work / "bin/tools/test.lib").write_bytes(b"archive")
        (work / "compile_commands.json").write_text('[{"arguments":["cl.exe"]}]')
        result = subprocess.CompletedProcess([], status, output, stderr)
        with patch("subprocess.run", return_value=result):
            SDK.copy_libraries(args, [library], work / "SDK")
        self.assertEqual(library["msvc_runtime"], runtime)

    def test_real_directive_forms_and_c_only_members(self):
        for runtime, crt, cpp, marker in (
                ("MD", "MSVCRT", "msvcprt", "MD_DynamicRelease"),
                ("MT", "LIBCMT", "libcpmt", "MT_StaticRelease"),
                ("MDd", "MSVCRTD", "msvcprtd", "MDd_DynamicDebug"),
                ("MTd", "LIBCMTD", "libcpmtd", "MTd_StaticDebug")):
            with self.subTest(runtime=runtime):
                member = f"   /DEFAULTLIB:{crt}\n   /DEFAULTLIB:OLDNAMES\n"
                self.archive(runtime, member)
                self.archive(runtime, f"   /FAILIFMISMATCH:RuntimeLibrary={marker}\n"
                             f"   /DEFAULTLIB:{cpp}\n" + member * 2)
                self.archive(runtime, f'-defaultlib:"{crt.lower()}.lib"')

    def test_reject_mixed_crt_failed_dump_or_incidental_match(self):
        md = "/DEFAULTLIB:MSVCRT"
        for output in (md + "\n/DEFAULTLIB:LIBCMT", md + " /DEFAULTLIB:LIBCMT",
                       md + "\n/DEFAULTLIB:libcpmt", md + "\n/FAILIFMISMATCH:RuntimeLibrary=MT_StaticRelease",
                       md + '\n/FAILIFMISMATCH:"RuntimeLibrary=unrecognized"', "/DEFAULTLIB:msvcprt",
                       "/FAILIFMISMATCH:RuntimeLibrary=MD_DynamicRelease", '/DEFAULTLIB:"MSVCRT.lib',
                       "/DEFAULTLIB:NOT_MSVCRT", "/DEFAULTLIB:MSVCRT.lib.old", "/NODEFAULTLIB:MSVCRT",
                       "Dump of file C:/msvcrt/test.lib", "warning: " + md):
            with self.subTest(output=output), self.assertRaises(SystemExit):
                self.archive("MD", output)
        with self.assertRaises(SystemExit):
            self.archive("MDd", md + "\n/DEFAULTLIB:MSVCRTD")
        with self.assertRaises(SystemExit):
            self.archive("MD", "", stderr=md)
        with self.assertRaises(SystemExit):
            self.archive("MD", md, status=1)


class ToolSDKLayout(unittest.TestCase):
    def stage(self, platform, enabled):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        work = Path(temp.name)
        root = work / "SDK"
        args = SimpleNamespace(repo_root=ROOT, platform=platform, package_root=root,
                               mode="release", arch="arm64", runtime="MD" if platform == "windows" else None,
                               build_dir=work / "build", workspace=work, mcpp="mcpp", profile="release",
                               executable=[], with_tools=enabled)
        base = SDK.link_order(ROOT, platform)
        # Simulate a build of all libraries, even for the default package.
        tools = SDK.tool_libraries(SimpleNamespace(**(vars(args) | {"with_tools": True})),
                                   base, SDK.package_dependencies)
        for item in base + tools:
            folder = args.build_dir / "bin" / item["package"]
            folder.mkdir(parents=True)
            name = item["name"]
            archive = name + ".lib" if platform == "windows" else f"lib{name}.a"
            (folder / archive).write_bytes(name.encode())
        (root / "include").mkdir(parents=True)
        (root / "include/fixture.hpp").write_text("#pragma once\n")
        (root / "README.md").write_text("fixture\n")
        fake = {"check_clean": None, "git": "fixture", "mcpp_info": {},
                "compiler_info": {}, "linux_package_versions": {}, "link_edge": [],
                "vendored_dependencies": [], "msvc_runtime": "MD"}
        with ExitStack() as stack:
            mocks = {k: stack.enter_context(patch.object(SDK, k, return_value=v))
                     for k, v in fake.items()}
            (SDK.stage_macos if platform == "macos" else SDK.finalize)(args)
            if platform == "windows":
                self.assertEqual(mocks["msvc_runtime"].call_count, len(base) + 2 * enabled)
        manifest = json.loads((root / "manifest.json").read_bytes())
        self.assertEqual(manifest["link_names"], [entry["name"] for entry in base])
        self.assertEqual(manifest["package"].endswith("-tools"), enabled)
        sample = root / manifest["consumer_sample"]
        for case in ("devtools", "ui_testing", "tools"):
            self.assertEqual((sample / f"{case}.cpp").exists(), enabled)
        self.assertTrue((sample / "observation.cpp").exists())
        selected = manifest.get("components", {})
        self.assertEqual(set(selected), {"devtools", "ui_testing"} if enabled else set())
        paths = set(manifest["libraries"])
        for name, record in selected.items():
            self.assertEqual(record["target"], "cgpui::" + name)
            self.assertEqual(record["requires"], ["cgpui::cgpui"])
            self.assertNotIn(record["library"], manifest["libraries"])
            paths.add(record["library"])
            raw = (root / record["library"]).read_bytes()
            self.assertEqual(raw, ("cgpui_" + name).encode())
            if platform != "macos":
                entry = next(x for x in manifest["files"] if x["path"] == record["library"])
                self.assertEqual(entry["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual(paths, {f"lib/{p.name}" for p in (root / "lib").iterdir() if p.is_file()})
        return manifest

    def test_default_and_tools_have_identical_base_dependencies(self):
        for platform in ("windows", "linux", "macos"):
            with self.subTest(platform=platform):
                base, tools = self.stage(platform, False), self.stage(platform, True)
                for k in ("link_names", "libraries", "library_origins", "system_libraries"):
                    self.assertEqual(base[k], tools[k])

    def test_refuse_unreviewed_tool_dependencies_or_leakage_into_base(self):
        args = SimpleNamespace(repo_root=ROOT, platform="windows", with_tools=True)
        libs = SDK.link_order(ROOT, "windows")
        with self.assertRaisesRegex(SystemExit, "unexpected SDK tool"):
            SDK.tool_libraries(args, libs, lambda root, platform: [root / "../other"])
        args.with_tools = False
        for name in ("cgpui_devtools", "cgpui_ui_testing"):
            with self.assertRaisesRegex(SystemExit, "default SDK graph"):
                SDK.tool_libraries(args, libs + [{"name": name}], SDK.package_dependencies)


if __name__ == "__main__":
    unittest.main()
