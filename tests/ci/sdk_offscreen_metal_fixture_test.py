"""Metal adapter headers ship with the tree, but neither factory is an SDK library."""
from types import SimpleNamespace
import unittest

from sdk_offscreen_audit_fixture_test import installation, library
from sdk_consumer_stage import PACKER, ROOT
from sdk_offscreen_audit import check_install, link_orders


ADAPTERS = ("native_metal", "external_metal")


class MetalAdapterExclusion(unittest.TestCase):
    def test_default_graph_rejects_adapter_by_target_or_package(self):
        for platform in ("windows", "linux", "macos"):
            base = PACKER.link_order(ROOT, platform)
            for enabled in ((False,) if platform == "macos" else (False, True)):
                args = SimpleNamespace(repo_root=ROOT, platform=platform, with_offscreen=enabled)
                optional = PACKER.optional_libraries(args, base)
                self.assertFalse(set(ADAPTERS) & {lib["component"] for lib in optional})
                for part in ADAPTERS:
                    for extra in (dict(name="cgpui_" + part), dict(name="alias", package=part.replace("_", "-"))):
                        with self.subTest(platform=platform, enabled=enabled, extra=extra):
                            with self.assertRaisesRegex(SystemExit, "default SDK graph"):
                                PACKER.optional_libraries(args, base + [extra])

    def test_headers_allowed_but_archives_and_components_rejected(self):
        for platform in ("windows", "linux"):
            for enabled in (False, True):
                row, base = installation(platform, enabled)
                row["files"].extend(dict(path=f"include/cgpui/renderer/{part}.hpp") for part in ADAPTERS)
                check_install(row, enabled, base)
                for part in ADAPTERS:
                    archive = library(platform, "cgpui_" + part)
                    leaked = dict(row, files=row["files"] + [dict(path=archive)])
                    with self.subTest(platform=platform, enabled=enabled, part=part):
                        with self.assertRaisesRegex(ValueError, "SDK base"):
                            check_install(leaked, enabled, base + [archive])
                        with self.assertRaisesRegex(ValueError, "SDK base"):
                            link_orders(base + [archive])
                        with self.assertRaises(ValueError):
                            check_install(leaked, enabled, base)
                        component = dict(library=archive, target="cgpui::" + part, package=part.replace("_", "-"),
                                         requires=["cgpui::native_pass"])
                        leaked["components"] = {**row["components"], part: component}
                        with self.assertRaisesRegex(ValueError, "metadata"):
                            check_install(leaked, enabled, base)


if __name__ == "__main__":
    unittest.main()
