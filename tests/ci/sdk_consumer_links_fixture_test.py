"""Small CMake File API replies with synthetic SDK paths; no compiler required."""

import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_links import audit_links, calendar_members


class LinkReplyFixture(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory(prefix="SDK import ")
        self.addCleanup(tmp.cleanup)
        self.build = Path(tmp.name).resolve() / "build"
        self.sdk = Path(tmp.name).resolve() / "Installed SDK"
        (self.sdk / "lib").mkdir(parents=True)
        self.reply = self.build / ".cmake/api/v1/reply"
        self.reply.mkdir(parents=True)
        self.write("index-01.json", {"objects": [{"kind": "codemodel", "version": {"major": 2},
                                                  "jsonFile": "model.json"}]})

    def write(self, name, data):
        (self.reply / name).write_text(json.dumps(data), encoding="utf-8")

    def stage(self, windows=False, tools=True, widgets=True):
        self.windows = windows
        self.tools = tools
        self.widgets = widgets
        self.base = [self.lib(part) for part in ("ui", "core")]
        cases = {"sdk_consumer": self.base, "sdk_observation_consumer": self.base}
        if tools:
            cases["sdk_tools_consumer"] = [self.lib("devtools"), self.lib("ui_testing"), *self.base]
            for part in ("devtools", "ui_testing"):
                cases[f"sdk_{part}_consumer"] = [self.lib(part), *self.base]
        if widgets:
            cases["sdk_viewport_consumer"] = [self.lib("viewport")]
            cases["sdk_data_grid_consumer"] = [self.lib("data_grid"), self.lib("viewport"), *self.base]
            cases["sdk_workspace_consumer"] = [self.lib("dock"), self.lib("dates"), *cases["sdk_data_grid_consumer"]]
            for part in ("dock", "dates"):
                cases[f"sdk_{part}_consumer"] = [self.lib(part), *self.base]
        self.entries = []
        for name, paths in cases.items():
            for path in paths:
                (self.sdk / path).touch()
            self.entries.append({"name": name, "jsonFile": name + ".json"})
            self.link(name, paths)
        self.configure()
        return cases

    def lib(self, name):
        return f"lib/cgpui_{name}.lib" if self.windows else f"lib/libcgpui_{name}.a"

    def configure(self, config="Release"):
        self.write("model.json", {"configurations": [{"name": config, "targets": self.entries}]})

    def link(self, name, paths):
        fragments = [{"role": "flags", "fragment": "/O2" if self.windows else "-O3"}]
        for path in paths:
            value = (self.sdk / path).as_posix()
            if self.windows:
                value = value.replace("/", "\\")
            fragments.append({"role": "libraries", "fragment": f'"{value}"'})
        system = "kernel32.lib User32.lib advapi32.lib" if self.windows else "-lm -lwayland-client"
        fragments.append({"role": "libraries", "fragment": system})
        self.write(name + ".json", {"name": name, "type": "EXECUTABLE", "link": {"commandFragments": fragments}})

    def audit(self):
        return audit_links(self.build, self.sdk, self.base, self.tools, self.widgets)


class SDKConsumerLinksTest(LinkReplyFixture):
    def test_all_sdk_variants_preserve_actual_link_order(self):
        for windows in (False, True):
            for tools in (False, True):
                for widgets in (False, True):
                    with self.subTest(windows=windows, tools=tools, widgets=widgets):
                        self.assertEqual(self.stage(windows, tools, widgets), self.audit())

    def test_foreign_archive_with_matching_basename_is_not_a_system_library(self):
        for windows in (False, True):
            self.stage(windows)
            foreign = self.build / Path(self.base[0]).name
            foreign.touch()
            self.link("sdk_consumer", [foreign, self.base[1]])
            with self.subTest(windows=windows), self.assertRaisesRegex(ValueError, "foreign"):
                self.audit()

    def test_workspace_allows_viewport_after_base_but_never_before_grid(self):
        name = "sdk_workspace_consumer"
        dock, dates, grid, viewport, *base = self.stage()[name]
        order = [dock, dates, grid, *base, viewport]
        self.link(name, order)
        self.assertEqual(self.audit()[name], order)
        self.link(name, [dock, dates, viewport, grid, *base])
        with self.assertRaisesRegex(ValueError, name):
            self.audit()

    def test_no_default_leaks_duplicate_archives_or_reordering(self):
        self.stage()
        grid, viewport = self.lib("data_grid"), self.lib("viewport")
        for name, paths in (("sdk_consumer", [self.lib("dock"), *self.base]),
                            ("sdk_observation_consumer", self.base[::-1]),
                            ("sdk_tools_consumer", [self.lib("devtools"), *self.base]),
                            ("sdk_data_grid_consumer", [grid, viewport, viewport, *self.base]),
                            ("sdk_data_grid_consumer", [viewport, grid, *self.base]),
                            ("sdk_viewport_consumer", [viewport, *self.base])):
            with self.subTest(name=name, paths=paths), self.assertRaisesRegex(ValueError, name):
                self.link(name, paths)
                self.audit()
            self.stage()

    def test_missing_file_rejected_even_if_link_fragment_is_present(self):
        self.stage()
        (self.sdk / self.lib("viewport")).unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            self.audit()

    def test_calendar_map_requires_real_objects_and_no_editor(self):
        path = self.build / "sdk_dates_consumer.map"
        for win, form in ((True, " 0001:004 symbol f cgpui_dates:{}.obj\n"),
                          (False, "/tmp/Local SDK/lib/libcgpui_dates.a({}.o)\n")):
            body = "".join(form.format(x) for x in ("picker", "layout", "selection"))
            path.write_text(body)
            self.assertEqual(len(calendar_members(path, win)), 3)
            for invalid in ("LOAD lib/libcgpui_dates.a", body + form.format("field"),
                            body + form.format("paint").replace("cgpui_dates", "cgpui_ui")):
                path.write_text(invalid)
                with self.assertRaisesRegex(ValueError, "calendar"):
                    calendar_members(path, win)

    def test_wrong_config_missing_or_duplicate_targets_rejected(self):
        self.stage()
        self.configure("Debug")
        with self.assertRaisesRegex(ValueError, "Release"):
            self.audit()
        self.entries.append(self.entries[0])
        self.configure()
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.audit()
        self.entries.clear()
        self.configure()
        with self.assertRaisesRegex(ValueError, "Missing"):
            self.audit()


if __name__ == "__main__":
    unittest.main()
