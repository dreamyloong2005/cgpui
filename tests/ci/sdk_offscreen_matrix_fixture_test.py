"""Installed offscreen consumers: fixed-source controls, loaded objects and synthetic CMake replies."""

from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_consumer_links_fixture_test import LinkReplyFixture
from sdk_consumer_links import audit_orders
from sdk_offscreen_audit import link_orders
from sdk_offscreen_matrix import compare, loaded

DEFAULT = ("sdk_consumer", "sdk_observation_consumer")


def controls():
    files = [dict(path=path, sha256="a" * 64, size=32) for path in
             ("lib/cgpui_ui.lib", "share/cgpui/sdk_consumer/main.cpp", "lib/cmake/cgpui/cgpuiConfig.cmake")]
    programs = {name: dict(links=["lib/cgpui_ui.lib"], direct_imports=["kernel32.dll"],
                           bytes=1024, sha256="b" * 64) for name in DEFAULT}
    base = dict(archive_bytes=64, extracted_bytes=96, files=files, programs=programs)
    extended = deepcopy(base)
    extended.update(archive_bytes=80, extracted_bytes=128)
    extended["files"][-1]["sha256"] = "c" * 64  # generated optional component declarations
    extended["files"].append(dict(path="lib/cgpui_compute.lib", sha256="d" * 64, size=32))
    extended["programs"]["sdk_compute_consumer"] = dict(links=["lib/cgpui_compute.lib", "lib/cgpui_ui.lib"])
    return base, extended


class OffscreenControls(unittest.TestCase):
    def test_reject_missing_default_controls_in_either_installation(self):
        for name in DEFAULT:
            for index in (0, 1):
                rows = controls()
                del rows[index]["programs"][name]
                with self.subTest(name=name, index=index), self.assertRaises(ValueError):
                    compare(*rows)
        base, extended = controls()
        base["programs"]["sdk_compute_consumer"] = extended["programs"]["sdk_compute_consumer"]
        with self.assertRaises(ValueError):
            compare(base, extended)

    def test_report_program_hash_and_size_deltas_separately(self):
        base, extended = controls()
        extended["programs"][DEFAULT[1]].update(bytes=1020, sha256="c" * 64)
        self.assertEqual(compare(base, extended), dict(archive_bytes=16, extracted_bytes=32,
                         sdk_consumer=dict(bytes=0, identical=True),
                         sdk_observation_consumer=dict(bytes=-4, identical=False)))
        extended["programs"][DEFAULT[1]]["bytes"] = 1024
        self.assertEqual(compare(base, extended)[DEFAULT[1]], dict(bytes=0, identical=False))

    def test_reject_default_dependency_and_shared_input_drift(self):
        for name in DEFAULT:
            for field, value in (("links", "lib/cgpui_compute.lib"), ("direct_imports", "new.dll")):
                base, extended = controls()
                extended["programs"][name][field].append(value)
                with self.subTest(name=name, field=field), self.assertRaisesRegex(ValueError, name):
                    compare(base, extended)
        for index in (0, 1):
            base, extended = controls()
            extended["files"][index]["sha256"] = "f" * 64
            with self.assertRaises(ValueError):
                compare(base, extended)


class OffscreenConsumer(LinkReplyFixture):
    def test_maps_require_transitive_native_objects_and_no_foreign_code(self):
        win_map = " 0001:004 symbol f cgpui_{}:{}.obj\n"
        elf_map = "/tmp/Local SDK/lib/libcgpui_{}.a({}.o)\n"
        for win, backend, pattern in ((True, "dx12", win_map), (True, "vulkan", win_map), (False, "vulkan", elf_map)):
            target = f"sdk_{backend}_interop_consumer"
            path = self.build / (target + ".map")
            self.windows = win
            parts = ("native_" + backend, "external_" + backend, "native_pass")
            components = {part: dict(library=self.lib(part)) for part in (*parts, "compute")}
            program = dict(links=[self.lib(part) for part in (*parts, "core", "renderer_" + backend)])
            expected = sorted("cgpui_" + part + ":" + part for part in parts)
            member = pattern.format
            factories = "".join(member(part, part) for part in parts)
            body = factories + member("renderer_" + backend, backend + "_producer")
            path.write_text(body + member("core", "utf8") + member("native_pass", "native_pass"))
            self.assertEqual(loaded(self.build, target, program, components, win), expected)
            with self.assertRaisesRegex(ValueError, "factory pulled"):
                single = f"sdk_external_{backend}_consumer"
                (self.build / (single + ".map")).write_text(body.replace(member(parts[0], parts[0]), ""))
                loaded(self.build, single, dict(links=program["links"][1:]), components, win)
            for invalid in (factories, "LOAD " + self.lib("native_pass"), body.replace(member("native_pass", "native_pass"), ""),
                            body + member("compute", "compute_pass"), body + member("devtools", "session")):
                path.write_text(invalid)
                with self.subTest(windows=win, body=invalid), self.assertRaisesRegex(ValueError, target):
                    loaded(self.build, target, program, components, win)

    def test_standalone_file_api_requires_the_exact_direct_then_transitive_inputs(self):
        name = "sdk_graph_pipeline_consumer"
        for win in (False, True):
            self.stage(win, tools=False, widgets=False)
            orders = link_orders(self.base)
            cases = {target: allowed[0] for target, allowed in orders.items()}
            self.entries.clear()
            for target, paths in cases.items():
                self.entries.append({"name": target, "jsonFile": target + ".json"})
                for path in paths:
                    (self.sdk / path).touch()
                self.link(target, paths)
            self.configure()
            self.assertEqual(audit_orders(self.build, self.sdk, self.base, orders), cases)
            graph, image, compute, mesh, *base = cases[name]
            for paths in ([graph, image, compute, *base], [mesh, graph, image, compute, *base],
                          [graph, image, compute, mesh, mesh, *base], [self.lib("native_pass"), *cases[name]]):
                self.link(name, paths)
                with self.subTest(windows=win, paths=paths), self.assertRaisesRegex(ValueError, name):
                    audit_orders(self.build, self.sdk, self.base, orders)
            self.link(name, cases[name])
            self.entries.pop()
            self.configure()
            with self.assertRaisesRegex(ValueError, "Missing"):
                audit_orders(self.build, self.sdk, self.base, orders)


if __name__ == "__main__":
    unittest.main()
