"""Check installed offscreen closures without running a compiler or a renderer."""

from copy import deepcopy
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_cases import COMBINED, VARIANTS
from sdk_consumer_inventory import check_install as check_legacy
from sdk_consumer_stage import PACKER, ROOT
from sdk_offscreen_audit import check_install, link_orders


def library(platform, name):
    return f"lib/{name}.lib" if platform == "windows" else f"lib/lib{name}.a"


def installation(platform, enabled, variant="base"):
    args = SimpleNamespace(repo_root=ROOT, platform=platform, with_offscreen=enabled)
    args.with_tools, args.with_widgets, args.with_content = VARIANTS[variant]
    default = PACKER.link_order(ROOT, platform)
    optional = PACKER.optional_libraries(args, default)
    base = [library(platform, item["name"]) for item in default]
    for item in optional:
        item["path"] = library(platform, item["name"])
    files = base + [item["path"] for item in optional]
    if variant == COMBINED:
        suffix = ".exe" if platform == "windows" else ""
        files.extend(["bin/hello_window" + suffix, "bin/example_workbench" + suffix])
    files.extend("share/cgpui/sdk_consumer/" + name for name in PACKER.consumer_files(args))
    return dict(files=[dict(path=path) for path in files], components=PACKER.component_manifest(optional)), base


class OffscreenAudit(unittest.TestCase):
    def test_two_variants_without_extending_the_legacy_matrix(self):
        self.assertEqual(len(VARIANTS), 8)
        for platform in ("windows", "linux"):
            for enabled in (False, True):
                row, base = installation(platform, enabled)
                original = deepcopy(row)
                check_install(row, enabled, base)
                self.assertEqual(row, original)
                with self.assertRaises(ValueError):
                    check_install(row, not enabled, base)
                if enabled:
                    with self.assertRaises(ValueError):
                        check_legacy(row, "base", base)
                else:
                    check_legacy(row, "base", base)

    def test_exact_inventory_including_combined(self):
        for platform in ("windows", "linux"):
            for enabled, variant in ((False, "base"), (True, "base"), (True, COMBINED)):
                row, base = installation(platform, enabled, variant)
                check_install(row, enabled, base, variant=variant)
                files = row["files"]
                for i, entry in enumerate(files):
                    with self.subTest(path=entry["path"]), self.assertRaises(ValueError):
                        check_install(dict(row, files=files[:i] + files[i + 1:]), enabled, base, variant=variant)
                for extra in (files[-1]["path"], "lib/cgpui_dock.lib", "lib/cgpui_dock.LIB", "lib/libcgpui_native_dx12.a",
                              "lib/libcgpui_compute.a", "share/cgpui/sdk_consumer/offscreen/local.cpp",
                              "share/cgpui/sdk_consumer/widgets/dock.cpp", "bin/extra.exe"):
                    with self.subTest(extra=extra), self.assertRaises(ValueError):
                        check_install(dict(row, files=files + [dict(path=extra)]), enabled, base, variant=variant)

    def test_metadata_is_checked_independently_of_present_archives(self):
        row, base = installation("windows", True, COMBINED)
        with self.assertRaises(ValueError):
            check_install(row, True, base)
        for part, key, bad in (
                ("charts", "requires", ["cgpui::cgpui"]),
                ("scene_gltf", "requires", ["cgpui::scene_pass", "cgpui::scene3d", "cgpui::cgpui"]),
                ("render_graph", "requires", ["cgpui::cgpui"]),
                ("external_vulkan", "requires", ["cgpui::native_vulkan"]),
                ("native_dx12", "target", "cgpui::external_dx12"),
                ("mesh_pass", "package", "mesh_pass"),
                ("image_filter", "library", row["components"]["compute"]["library"])):
            altered = deepcopy(row)
            altered["components"][part][key] = bad
            with self.subTest(part=part), self.assertRaisesRegex(ValueError, "metadata"):
                check_install(altered, True, base, variant=COMBINED)

    def test_exact_direct_then_transitive_archive_orders(self):
        for platform in ("windows", "linux"):
            row, base = installation(platform, True)
            cases = {part: [part] for part in
                     ("scene_pass", "native_pass", "image_filter", "compute", "mesh_pass")}
            cases.update(scene3d=["scene3d", "scene_pass"], scene_gltf=["scene_gltf", "scene3d", "scene_pass"],
                         render_graph=["render_graph", "mesh_pass"],
                         graph_pipeline=["render_graph", "image_filter", "compute", "mesh_pass"])
            for api in (("vulkan", "dx12") if platform == "windows" else ("vulkan",)):
                native, external = "native_" + api, "external_" + api
                cases[native] = [native, "native_pass"]
                cases[external] = [external, "native_pass"]
                cases[api + "_interop"] = [native, external, "native_pass"]
            expected = {f"sdk_{name}_consumer": [[library(platform, "cgpui_" + part) for part in parts] + base]
                        for name, parts in cases.items()}
            self.assertEqual(link_orders(base), expected)
            self.assertEqual(set(row["components"]), {part for parts in cases.values() for part in parts})

    def test_invalid_base_orders_and_optional_archive_leaks(self):
        row, base = installation("linux", False)
        for invalid in ([], base * 2, base + ["lib/cgpui_core.lib"], base + ["../lib/libcgpui_core.a"],
                        base + ["lib/libcgpui_external_dx12.a"], base + ["lib/libcgpui_render_graph.a"]):
            for check in (link_orders, lambda order: check_install(row, False, order)):
                with self.subTest(base=invalid), self.assertRaises(ValueError):
                    check(invalid)
        dock = "lib/libcgpui_dock.a"
        row["files"].append(dict(path=dock))
        with self.assertRaisesRegex(ValueError, "Optional archive"):
            check_install(row, False, base + [dock])

    def test_bad_receipt_or_platform_alias_never_counts_as_an_installation(self):
        row, base = installation("windows", True)
        for files in (None, {}, [None], [{"path": None}], [{}]):
            with self.subTest(files=files), self.assertRaises(ValueError):
                check_install(dict(row, files=files), True, base)
        with self.assertRaises(ValueError):
            link_orders(base + ["lib/CGPUI_NATIVE_DX12.lib"])


if __name__ == "__main__":
    unittest.main()
