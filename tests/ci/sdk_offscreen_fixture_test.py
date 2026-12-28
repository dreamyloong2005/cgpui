"""Check the optional graph against actual package manifests, without building."""

from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_cases import VARIANTS
from sdk_consumer_stage import PACKER, ROOT
from sdk_package_offscreen import offscreen_libraries

BASE = ["cgpui::cgpui"]
PORTABLE = {
    "scene_pass": BASE, "scene3d": ["cgpui::scene_pass", *BASE],
    "scene_gltf": ["cgpui::scene3d", "cgpui::scene_pass", *BASE],
    "image_filter": BASE, "mesh_pass": BASE, "compute": BASE,
    "render_graph": ["cgpui::mesh_pass", *BASE], "native_pass": BASE,
    "native_vulkan": ["cgpui::native_pass"], "external_vulkan": ["cgpui::native_pass"],
}
WINDOWS = {**PORTABLE, "native_dx12": ["cgpui::native_pass"], "external_dx12": ["cgpui::native_pass"]}


class OffscreenSDK(unittest.TestCase):
    def test_exact_platform_graph_and_no_implicit_old_groups(self):
        for platform, expected in (("windows", WINDOWS), ("linux", PORTABLE)):
            args = SimpleNamespace(repo_root=ROOT, platform=platform, with_offscreen=True)
            base = PACKER.link_order(ROOT, platform)
            libs = PACKER.optional_libraries(args, base)
            self.assertEqual({x["component"]: x["requires"] for x in libs}, expected)
            self.assertEqual(len(libs), len(expected))
            for lib in libs:
                self.assertEqual(lib["name"], "cgpui_" + lib["component"])
                self.assertEqual(lib["package"], lib["component"].replace("_", "-"))
            self.assertEqual(PACKER.suffix(args), "-offscreen")
            self.assertEqual(set(PACKER.consumer_files(args)) - set(PACKER.consumer_files(SimpleNamespace())),
                             {"offscreen/main.cpp", "offscreen/CMakeLists.txt"})
            self.assertIn("external_vulkan", PACKER.component_readme(args))

    def test_previous_variants_do_not_import_offscreen(self):
        base = PACKER.link_order(ROOT, "windows")
        self.assertEqual(len(VARIANTS), 8)
        for name, (tools, widgets, content) in VARIANTS.items():
            args = SimpleNamespace(repo_root=ROOT, platform="windows", with_tools=tools,
                                   with_widgets=widgets, with_content=content)
            suffix = "" if name == "base" else "-" + name
            old = PACKER.optional_libraries(args, base)
            self.assertEqual(PACKER.suffix(args), suffix)
            self.assertFalse(WINDOWS.keys() & {lib["component"] for lib in old})
            self.assertFalse(any(path.startswith("offscreen/") for path in PACKER.consumer_files(args)))
            args.with_offscreen = True
            self.assertEqual(PACKER.suffix(args), suffix + "-offscreen")
            self.assertEqual(PACKER.optional_libraries(args, base),
                             old + offscreen_libraries(args, base, PACKER.package_dependencies))

    def test_reject_reverse_edges_and_graph_drift(self):
        args = SimpleNamespace(repo_root=ROOT, platform="linux")
        base = PACKER.link_order(ROOT, "linux")
        for component in WINDOWS:
            with self.assertRaisesRegex(SystemExit, "default SDK graph"):
                PACKER.optional_libraries(args, base + [{"name": "cgpui_" + component}])
        args.with_offscreen = True
        for missing in ("cgpui_ui", "cgpui_core", "cgpui_renderer"):
            with self.assertRaisesRegex(SystemExit, "require the SDK"):
                PACKER.optional_libraries(args, [lib for lib in base if lib["name"] != missing])
        for platform, parts in (("windows", WINDOWS), ("linux", PORTABLE)):
            args.platform = platform
            for component in parts:
                package = component.replace("_", "-")

                def drift(root, host):
                    normal = PACKER.package_dependencies(root, host)
                    return normal + [root.parent / "devtools"] if root.name == package else normal

                with self.subTest(package=package), self.assertRaisesRegex(SystemExit, package):
                    offscreen_libraries(args, PACKER.link_order(ROOT, platform), drift)
        args.platform = "macos"
        with self.assertRaisesRegex(SystemExit, "Windows or Linux"):
            PACKER.optional_libraries(args, PACKER.link_order(ROOT, "macos"))

    def test_opt_in_cli_and_duplicate_rejection(self):
        command = ["sdk-package.py", "finalize", "--platform", "linux", "--mode", "release",
                   "--repo-root", ".", "--workspace", ".", "--build-dir", ".", "--profile", "release",
                   "--mcpp", "mcpp", "--package-root", "."]
        for flags in ([], ["--with-offscreen"]):
            with patch.object(sys, "argv", command + flags), patch.object(PACKER, "finalize") as finalize:
                self.assertEqual(PACKER.main(), 0)
                self.assertEqual(finalize.call_args.args[0].with_offscreen, len(flags))
        for invalid in (["--with-offs"], ["--with-offscreen"] * 2):
            with patch.object(sys, "argv", command + invalid), patch.object(PACKER, "finalize") as finalize:
                with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
                    PACKER.main()
                self.assertEqual(error.exception.code, 2)
                finalize.assert_not_called()


if __name__ == "__main__":
    unittest.main()
