"""SDK comparisons use complete, like-for-like observations, not just EXE sizes."""

from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_compare import compare, difference


HASH = "1" * 64
NEW = "2" * 64
SAMPLE = "share/cgpui/sdk_consumer/"
TARGET = "sdk_workspace_consumer"


def library(part):
    return f"lib/cgpui_{part}.lib"


def variant(tools, widgets, size):
    paths = ["include/cgpui/ui.hpp", library("ui"), "lib/cmake/cgpui/cgpuiConfig.cmake",
             "lib/cmake/cgpui/cgpuiConfigVersion.cmake"]
    sample = ["main.cpp", "observation.cpp", "CMakeLists.txt", "xmake.lua"]
    cases = {"main": [], "observation": []}
    if tools:
        cases.update(devtools=["devtools"], ui_testing=["ui_testing"], tools=["devtools", "ui_testing"])
        sample += ["devtools.cpp", "ui_testing.cpp", "tools.cpp"]
    if widgets:
        cases.update(dock=["dock"], dates=["dates"], viewport=["viewport"], data_grid=["data_grid", "viewport"],
                     workspace=["dock", "dates", "data_grid", "viewport"])
        sample += [f"widgets/{name}.cpp" for name in ("dock", "dates", "viewport", "data_grid", "workspace")]
        sample.append("widgets/CMakeLists.txt")
    components, programs = {}, {}
    for case, parts in cases.items():
        if case in parts:
            requires = [] if case == "viewport" else ["cgpui::cgpui"]
            if case == "data_grid":
                requires.insert(0, "cgpui::viewport")
            components[case] = dict(library=library(case), target="cgpui::" + case,
                                    package=case.replace("_", "-"), requires=requires)
            paths.append(library(case))
        links = [library(part) for part in parts]
        if case != "viewport":
            links.append(library("ui"))
        binary = dict(bytes=size, sha256=HASH, map_sha256=HASH, links=links,
                      sections=[dict(name=".text", file_bytes=size - 512, virtual_bytes=size)],
                      other_file_bytes=512, direct_imports=["kernel32.dll"], byte_delta=0, same_hash_as_first=True)
        if case == "dates":
            binary["calendar_members"] = ["cgpui_dates:" + s for s in ("civil", "format", "layout", "picker", "selection")]
        programs["sdk_consumer" if case == "main" else f"sdk_{case}_consumer"] = binary
    paths.extend(SAMPLE + name for name in sample)
    files = [dict(path=path, size=512, sha256=HASH) for path in sorted(paths)]
    return dict(archive_bytes=len(files) * 768, archive_sha256=HASH, extracted_bytes=len(files) * 512,
                files=files, components=components, tests=sorted(set(cases) - {"main"}), programs=programs)


def matrix(size=1_024_000):
    origin = dict(platform="windows", runtime="toolchain-coupled", system_libraries=["user32"],
                  compiler=dict(id="msvc", path="C:/cl.exe", version="19.44.35230", toolset="14.44.35207"),
                  mcpp=dict(version="2026.12.13.2"), command="mcpp build --profile release -j 2", result_sha256=HASH,
                  configuration=dict(profile="release", triple="x86_64-pc-windows-msvc", fingerprint="ab" * 8,
                                     outputDir="C:/build", platform=None, target=None, hostPlatform=None))
    variants = {key: variant("tools" in key, "widgets" in key, size)
                for key in ("base", "tools", "widgets", "tools-widgets")}
    return dict(schema_version=1, scope="local SDK subsets; not a clean release",
                fixed_source=True, origin=origin, variants=variants)


class SDKComparisonTest(unittest.TestCase):
    def test_elf_bss_is_not_part_of_file_size(self):
        old = dict(bytes=8500, file_sections={".text": 7000}, non_section_bytes=1500,
                   nobits={".bss": 1024}, direct_imports=["libc.so.6"], links=["lib/libcgpui_ui.a"])
        new = dict(old, bytes=8400, file_sections={".text": 6900}, nobits={".bss": 4096})
        self.assertEqual(difference(old, new, False)["sections"], {".text": -100})
        new["bytes"] += 1
        with self.assertRaisesRegex(ValueError, "ELF"):
            difference(old, new, False)

    def test_program_growth_uses_larger_of_absolute_and_relative_limits(self):
        for size, limit in ((1_024_000, 65_536), (5_120_000, 102_400)):
            for delta in (limit, limit + 1):
                old = matrix(size)
                new = deepcopy(old)
                for name in ("widgets", "tools-widgets"):
                    binary = new["variants"][name]["programs"][TARGET]
                    binary["bytes"] += delta
                    binary["sections"][0]["file_bytes"] += delta
                    binary["sha256"] = NEW
                with self.subTest(size=size, delta=delta):
                    review = compare(old, new)["review"]
                    self.assertEqual(bool(review), delta > limit)
                    if review:
                        self.assertTrue(any("tools-widgets" in row and TARGET in row for row in review))

    def test_added_imports_require_review_without_growth(self):
        new = matrix()
        for key in ("widgets", "tools-widgets"):
            new["variants"][key]["programs"][TARGET].update(direct_imports=["kernel32.dll", "new.dll"], sha256=NEW)
        review = compare(matrix(), new)["review"]
        self.assertTrue(any("widgets" in row and TARGET in row for row in review))

    def test_sdk_archive_and_installed_library_growth_are_not_executable_growth(self):
        new = matrix()
        for v in new["variants"].values():
            next(f for f in v["files"] if f["path"] == library("ui")).update(size=512 + 100_000, sha256=NEW)
            v.update(archive_sha256=NEW, archive_bytes=v["archive_bytes"] + 100_000,
                     extracted_bytes=v["extracted_bytes"] + 100_000)
        self.assertEqual(compare(matrix(), new)["review"], [])

    def test_mismatched_inputs_or_incomplete_accounting_are_rejected(self):
        new = matrix()
        origin = new["origin"]
        variant = new["variants"]["tools-widgets"]
        binary = variant["programs"][TARGET]
        changes = [(new, "fixed_source", False), (origin, "platform", "linux"),
                   (origin["compiler"], "version", "19.50"), (origin["configuration"], "profile", "debug"),
                   (origin, "system_libraries", ["user32", "extra"]), (origin["mcpp"], "version", "2027.1"),
                   (variant["components"]["data_grid"], "requires", ["cgpui::cgpui"]),
                   (binary, "links", binary["links"][::-1]), (variant, "extracted_bytes", 1),
                   (binary, "other_file_bytes", 3), (variant, "tests", variant["tests"][1:]),
                   (variant["programs"], TARGET, None), (new["variants"], "tools", None)]
        for obj, key, value in changes:
            saved = obj[key]
            if value is None:
                del obj[key]
            else:
                obj[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                compare(matrix(), deepcopy(new))
            obj[key] = saved

    def test_identical_sample_edit_across_both_widget_variants_is_still_a_different_workload(self):
        new = matrix()
        for name in ("widgets", "tools-widgets"):
            files = new["variants"][name]["files"]
            next(f for f in files if f["path"] == SAMPLE + "widgets/workspace.cpp")["sha256"] = NEW
        with self.assertRaises(ValueError):
            compare(matrix(), new)


if __name__ == "__main__":
    unittest.main()
