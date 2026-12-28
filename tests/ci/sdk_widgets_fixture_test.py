"""Assemble SDK variants from actual package graphs and stand-in archives."""

from contextlib import ExitStack
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/ci"))
from sdk_package_widgets import widget_libraries

SPEC = importlib.util.spec_from_file_location("sdk_package", ROOT / "scripts/ci/sdk-package.py")
SDK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SDK)

BASE = ["cgpui::cgpui"]
WIDGETS = {"dock": BASE, "dates": BASE, "viewport": [], "data_grid": ["cgpui::viewport", *BASE]}
TOOLS = {"devtools": BASE, "ui_testing": BASE}
STEMS = {"windows": "cgpui-sdk-windows-x64", "linux": "cgpui-sdk-linux-x86_64",
         "macos": "cgpui-macos-arm64"}


def stage(work, platform="linux", widgets=True, tools=False, omit=None, *, content=False):
    root = work / "SDK"
    args = SimpleNamespace(repo_root=ROOT, platform=platform, package_root=root,
                           mode="release", arch="arm64", runtime="MD" if platform == "windows" else None,
                           build_dir=work / "build", workspace=work, mcpp="mcpp", profile="release",
                           executable=[], with_widgets=widgets, with_tools=tools, with_content=content)
    # Build outputs may contain libraries not selected for distribution.
    optional = [{"name": "cgpui_" + part, "package": part.replace("_", "-")}
                for part in (*WIDGETS, *TOOLS, "raster", "charts", "markdown") if part != omit]
    for item in SDK.link_order(ROOT, platform) + optional:
        folder = args.build_dir / "bin" / item["package"]
        folder.mkdir(parents=True)
        name = item["name"]
        archive = name + ".lib" if platform == "windows" else f"lib{name}.a"
        (folder / archive).write_bytes(name.encode())
    (root / "include").mkdir(parents=True)
    (root / "include/fixture.hpp").write_text("#pragma once\n")
    (root / "README.md").write_text("fixture\n")
    fake = {"check_clean": None, "git": "fixture", "mcpp_info": {}, "compiler_info": {},
            "linux_package_versions": {}, "link_edge": [], "vendored_dependencies": [], "msvc_runtime": "MD"}
    with ExitStack() as stack:
        for key, value in fake.items():
            stack.enter_context(patch.object(SDK, key, return_value=value))
        (SDK.stage_macos if platform == "macos" else SDK.finalize)(args)
    return root, json.loads((root / "manifest.json").read_bytes())


class WidgetSDKLayout(unittest.TestCase):
    def test_consumer_sample_only_contains_reviewed_sources(self):
        with TemporaryDirectory() as tmp:
            work = Path(tmp)
            source = work / "examples/sdk_consumer"
            shutil.copytree(ROOT / "examples/sdk_consumer", source,
                            ignore=shutil.ignore_patterns("build", ".xmake", "target"))
            for extra in ("build/CMakeCache.txt", "widgets/target/scratch.exe", "scratch.cpp"):
                (source / extra).parent.mkdir(parents=True, exist_ok=True)
                (source / extra).write_bytes(b"local only")
            args = SimpleNamespace(repo_root=work, executable=[], platform="linux",
                                   with_tools=True, with_widgets=True)
            SDK.copy_programs(args, work / "stage")
            sample = work / "stage/share/cgpui/sdk_consumer"
            expected = {"CMakeLists.txt", "xmake.lua", "main.cpp", "observation.cpp",
                        "tools.cpp", "devtools.cpp", "ui_testing.cpp", "widgets/CMakeLists.txt",
                        "widgets/workspace.cpp", *(f"widgets/{part}.cpp" for part in WIDGETS)}
            self.assertEqual({p.relative_to(sample).as_posix() for p in sample.rglob("*") if p.is_file()},
                             expected)

    def check_variant(self, platform, widgets, tools):
        with TemporaryDirectory() as tmp:
            root, manifest = stage(Path(tmp), platform, widgets, tools)
            suffix = ("-tools" if tools else "") + ("-widgets" if widgets else "")
            self.assertEqual(manifest["package"], STEMS[platform] + "-release" + suffix)
            self.assertEqual(manifest["link_names"], [x["name"] for x in SDK.link_order(ROOT, platform)])
            sample = root / manifest["consumer_sample"]
            self.assertIn("CGPUI_SDK_TEST_WIDGETS", (sample / "CMakeLists.txt").read_text("utf-8"))
            self.assertEqual((sample / "widgets").exists(), widgets)
            if widgets:
                for name in ["CMakeLists.txt", "workspace.cpp", *(x + ".cpp" for x in WIDGETS)]:
                    self.assertTrue((sample / "widgets" / name).is_file(), name)
            for case in (*TOOLS, "tools"):
                self.assertEqual((sample / (case + ".cpp")).is_file(), tools)
            components = manifest.get("components", {})
            expected = (WIDGETS if widgets else {}) | (TOOLS if tools else {})
            self.assertEqual(set(components), set(expected))
            paths = set(manifest["libraries"])
            for part, requires in expected.items():
                record = components[part]
                self.assertEqual(record["target"], "cgpui::" + part)
                self.assertEqual(record["package"], part.replace("_", "-"))
                self.assertEqual(record["requires"], requires)
                path = record["library"]
                self.assertNotIn(path, paths)
                paths.add(path)
                raw = (root / path).read_bytes()
                self.assertEqual(raw, ("cgpui_" + part).encode())
                if platform != "macos":
                    entry = next(x for x in manifest["files"] if x["path"] == path)
                    self.assertEqual(entry["sha256"], hashlib.sha256(raw).hexdigest())
            self.assertEqual(paths, {f"lib/{p.name}" for p in (root / "lib").iterdir() if p.is_file()})
            return {k: manifest[k] for k in ("link_names", "libraries", "library_origins", "system_libraries")}

    def test_all_variants_keep_the_same_default_graph(self):
        for platform in STEMS:
            base = self.check_variant(platform, False, False)
            for widgets, tools in ((True, False), (True, True), (False, True)):
                with self.subTest(platform=platform, widgets=widgets, tools=tools):
                    self.assertEqual(base, self.check_variant(platform, widgets, tools))

    def test_refuse_changed_dependencies(self):
        args = SimpleNamespace(repo_root=ROOT, platform="linux", with_widgets=True)
        libs = SDK.link_order(ROOT, args.platform)
        for package in WIDGETS:
            def changed(root, platform):
                deps = SDK.package_dependencies(root, platform)
                if root.name != package:
                    return deps
                if package == "data_grid":
                    return [dep for dep in deps if dep.name != "viewport"]
                return deps + [root.parent / "devtools"]

            with self.subTest(package=package), self.assertRaises(SystemExit):
                widget_libraries(args, libs, changed)
        with self.assertRaises(SystemExit):
            widget_libraries(args, [], SDK.package_dependencies)

    def test_base_must_not_link_widgets_even_when_not_requested(self):
        args = SimpleNamespace(repo_root=ROOT, platform="windows", with_widgets=False)
        libs = SDK.link_order(ROOT, args.platform)
        for part in WIDGETS:
            with self.subTest(part=part), self.assertRaises(SystemExit):
                widget_libraries(args, libs + [{"name": "cgpui_" + part}], SDK.package_dependencies)

    def test_missing_transitive_archive_fails_packaging(self):
        with TemporaryDirectory() as tmp, self.assertRaisesRegex(SystemExit, "viewport"):
            stage(Path(tmp), omit="viewport")


if __name__ == "__main__":
    unittest.main()
