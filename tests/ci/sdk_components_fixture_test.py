"""Configure a relocated SDK with CMake; no compiler or real archives needed."""

import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/ci"))
SPEC = importlib.util.spec_from_file_location("sdk_package", ROOT / "scripts/ci/sdk-package.py")
PACKER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PACKER)

BASE = [{"name": "cgpui_ui", "path": "lib/libcgpui_ui.a"}]
TOOLS = [{"name": f"cgpui_{name}", "path": f"lib/libcgpui_{name}.a", "component": name,
          "requires": ["cgpui::cgpui"]}
         for name in ("devtools", "ui_testing")]


@unittest.skipUnless(shutil.which("cmake"), "cmake not installed")
class SDKComponentsTest(unittest.TestCase):
    def configure(self, body, *, tools=True, missing=None, reject=False):
        with tempfile.TemporaryDirectory(prefix="sdk fixture ") as tmp:
            work = Path(tmp)
            stage = work / "stage"
            (stage / "include").mkdir(parents=True)
            (stage / "lib").mkdir()
            for lib in BASE + (TOOLS if tools else []):
                if not missing or lib.get("component") != missing:
                    (stage / lib["path"]).touch()
            args = (stage, "0.1.0", "linux", "release", None, BASE, ["m"])
            if tools:
                PACKER.write_cmake(*args, TOOLS)
            else:
                PACKER.write_cmake(*args)
            sdk = stage.rename(work / "Installed SDK")
            (work / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.21)
project(Probe LANGUAGES NONE)
set(CMAKE_SIZEOF_VOID_P 8)
find_package(cgpui CONFIG REQUIRED)
if(TARGET cgpui::devtools OR TARGET cgpui::ui_testing)
  message(FATAL_ERROR "Unexpected default tool target")
endif()
message(STATUS "Checking components")
""" + body + """
message(STATUS "Components accepted")
get_target_property(base cgpui::cgpui INTERFACE_LINK_LIBRARIES)
if(NOT base STREQUAL "cgpui::cgpui_ui;m")
  message(FATAL_ERROR "Default link order changed: ${base}")
endif()
""", encoding="utf-8")
            result = subprocess.run(
                ["cmake", "-S", work, "-B", work / "build",
                 f"-Dcgpui_DIR={sdk.as_posix()}/lib/cmake/cgpui"],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
                timeout=45)
            self.assertIn("Checking components", result.stdout, result.stdout)
            if reject:
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertNotIn("Components accepted", result.stdout, result.stdout)
            else:
                self.assertEqual(result.returncode, 0, result.stdout)

    def test_each_component_is_independent_and_repeatable(self):
        for first, other in (("devtools", "ui_testing"), ("ui_testing", "devtools")):
            with self.subTest(first=first):
                self.configure(f"""
find_package(cgpui CONFIG REQUIRED COMPONENTS {first} OPTIONAL_COMPONENTS unknown)
if(NOT cgpui_{first}_FOUND OR NOT TARGET cgpui::{first} OR TARGET cgpui::{other} OR cgpui_unknown_FOUND)
  message(FATAL_ERROR "Incorrect component selection")
endif()
find_package(cgpui CONFIG REQUIRED COMPONENTS {other} {first})
foreach(name IN ITEMS devtools ui_testing)
  get_target_property(links cgpui::${{name}} INTERFACE_LINK_LIBRARIES)
  get_target_property(path cgpui::${{name}} IMPORTED_LOCATION)
  if(NOT links STREQUAL "cgpui::cgpui" OR NOT EXISTS "${{path}}" OR
     NOT path MATCHES "/lib/libcgpui_${{name}}[.]a$")
    message(FATAL_ERROR "Wrong tool dependencies or archive: ${{links}} ${{path}}")
  endif()
endforeach()
""")

    def test_optional_absence_does_not_break_base(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED OPTIONAL_COMPONENTS devtools ui_testing unknown)
if(cgpui_devtools_FOUND OR cgpui_ui_testing_FOUND OR cgpui_unknown_FOUND OR
   TARGET cgpui::devtools OR TARGET cgpui::ui_testing)
  message(FATAL_ERROR "Nonexistent component was offered")
endif()
""", tools=False)

    def test_do_not_combine_targets_from_two_prefixes(self):
        self.configure("""
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/Installed SDK/"
     DESTINATION "${CMAKE_CURRENT_SOURCE_DIR}/Second SDK")
set(cgpui_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Second SDK/lib/cmake/cgpui")
find_package(cgpui CONFIG REQUIRED COMPONENTS devtools)
""", reject=True)

    def test_missing_optional_tool_does_not_hide_the_other(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS devtools OPTIONAL_COMPONENTS ui_testing)
if(NOT TARGET cgpui::devtools OR TARGET cgpui::ui_testing OR cgpui_ui_testing_FOUND)
  message(FATAL_ERROR "Missing optional archive affected component selection")
endif()
""", missing="ui_testing")

    def test_required_absent_unknown_or_damaged_component_fails(self):
        for name, tools, missing in (("devtools", False, None), ("ui_testing", False, None),
                                     ("unknown", True, None), ("ui_testing", True, "ui_testing")):
            with self.subTest(name=name, tools=tools):
                self.configure(f"find_package(cgpui CONFIG REQUIRED COMPONENTS {name})",
                               tools=tools, missing=missing, reject=True)

    def test_repeated_import_checks_base_archives_again(self):
        self.configure("""
file(REMOVE "${CMAKE_CURRENT_SOURCE_DIR}/Installed SDK/lib/libcgpui_ui.a")
find_package(cgpui CONFIG REQUIRED COMPONENTS devtools)
""", reject=True)


if __name__ == "__main__":
    unittest.main()
