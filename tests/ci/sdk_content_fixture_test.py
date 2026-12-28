"""Verify manifests and exact sample files against each platform's real mcpp graph."""

import hashlib
from itertools import product
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_widgets_fixture_test import BASE, ROOT, SDK, STEMS, TOOLS, WIDGETS, stage

CONTENT = {"raster": BASE, "charts": ["cgpui::raster", *BASE], "markdown": BASE}
SOURCES = {"CMakeLists.txt", "telemetry.hpp", "notes.hpp", "charts.cpp", "raster.cpp",
           "markdown.cpp", "notebook.cpp"}


class ContentSDKLayout(unittest.TestCase):
    def test_each_combination_keeps_the_base_and_only_installs_selected_sources(self):
        for platform, tools, widgets in product(STEMS, (False, True), (False, True)):
            with self.subTest(platform=platform, tools=tools, widgets=widgets), TemporaryDirectory() as tmp:
                root, manifest = stage(Path(tmp), platform, widgets, tools, content=True)
                groups = {**(TOOLS if tools else {}), **(WIDGETS if widgets else {}), **CONTENT}
                suffix = ("-tools" if tools else "") + ("-widgets" if widgets else "") + "-content"
                self.assertEqual(manifest["package"], STEMS[platform] + "-release" + suffix)
                self.assertEqual(manifest["link_names"], [x["name"] for x in SDK.link_order(ROOT, platform)])
                self.assertEqual(set(manifest["components"]), groups.keys())
                sample = root / manifest["consumer_sample"]
                self.assertEqual((sample / "widgets").exists(), widgets)
                self.assertEqual((sample / "tools.cpp").is_file(), tools)
                content = sample / "content"
                self.assertEqual({p.name for p in content.iterdir()}, SOURCES)
                for name in SOURCES:
                    self.assertEqual((content / name).read_bytes(),
                                     (ROOT / "examples/sdk_consumer/content" / name).read_bytes())
                self.assertIn("CGPUI_SDK_TEST_CONTENT", (root / "README.md").read_text("utf-8"))
                for part, requires in groups.items():
                    path = f"lib/cgpui_{part}.lib" if platform == "windows" else f"lib/libcgpui_{part}.a"
                    self.assertNotIn(path, manifest["libraries"])
                    self.assertEqual(manifest["components"][part],
                                     dict(target="cgpui::" + part, library=path,
                                          package=part.replace("_", "-"), requires=requires))
                    raw = (root / path).read_bytes()
                    self.assertEqual(raw, ("cgpui_" + part).encode())
                    if platform != "macos":
                        entry = next(x for x in manifest["files"] if x["path"] == path)
                        self.assertEqual(entry["sha256"], hashlib.sha256(raw).hexdigest())

    def test_no_stray_content_when_disabled(self):
        with TemporaryDirectory() as tmp:
            root, manifest = stage(Path(tmp), widgets=True, tools=True)
            self.assertFalse((root / manifest["consumer_sample"] / "content").exists())
            self.assertFalse(any(p.stem.endswith(tuple(CONTENT)) for p in (root / "lib").iterdir()))

    def test_missing_archive_fails_even_if_another_variant_is_enabled(self):
        for part in CONTENT:
            with TemporaryDirectory() as tmp, self.subTest(part=part), self.assertRaisesRegex(SystemExit, part):
                stage(Path(tmp), omit=part, content=True)

    def test_refuse_default_graph_leaks_missing_base_and_changed_dependencies(self):
        args = SimpleNamespace(repo_root=ROOT, platform="windows", with_content=False)
        base = SDK.link_order(ROOT, args.platform)
        for part in CONTENT:
            with self.subTest(leak=part), self.assertRaisesRegex(SystemExit, "default"):
                SDK.optional_libraries(args, base + [{"name": "cgpui_" + part}])
        args.with_content = True
        for name in ("cgpui_ui", "cgpui_renderer"):
            with self.subTest(missing=name), self.assertRaises(SystemExit):
                SDK.optional_libraries(args, [lib for lib in base if lib["name"] != name])
        for part in CONTENT:
            def changed(root, platform):
                normal = SDK.package_dependencies(root, platform)
                return normal if root.name != part else normal[:-1] + [root.parent / "devtools"]

            with self.subTest(changed=part), self.assertRaisesRegex(SystemExit, part):
                SDK.content_libraries(args, base, changed)


if __name__ == "__main__":
    unittest.main()
