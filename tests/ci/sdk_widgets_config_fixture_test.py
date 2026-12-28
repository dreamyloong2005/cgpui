"""Exercise the installed CMake target graph, not the compiler or linker."""

from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_widgets_fixture_test import stage


@unittest.skipUnless(shutil.which("cmake"), "cmake not installed")
class InstalledSDKConfig(unittest.TestCase):
    def configure(self, body, *, widgets=True, tools=False, content=False, missing=None, reject=False):
        with TemporaryDirectory(prefix="widgets sdk ") as tmp:
            work = Path(tmp).resolve()
            root, manifest = stage(work, widgets=widgets, tools=tools, content=content)
            sdk = root.rename(work / "Installed SDK")
            if missing:
                (sdk / manifest["components"][missing]["library"]).unlink()
            (work / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.21)
project(Probe LANGUAGES NONE)
set(CMAKE_SIZEOF_VOID_P 8)
find_package(cgpui 0.1 CONFIG REQUIRED)
foreach(name IN ITEMS dock data_grid dates viewport devtools ui_testing charts markdown raster)
  if(TARGET cgpui::${name})
    message(FATAL_ERROR "Unexpected default target: ${name}")
  endif()
endforeach()
get_target_property(base cgpui::cgpui INTERFACE_LINK_LIBRARIES)
message(STATUS "Checking components")
""" + body + """
message(STATUS "Components accepted")
get_target_property(after cgpui::cgpui INTERFACE_LINK_LIBRARIES)
if(NOT after STREQUAL base)
  message(FATAL_ERROR "Default link graph changed")
endif()
""", encoding="utf-8")
            result = subprocess.run(
                ["cmake", "-S", work, "-B", work / "build",
                 f"-Dcgpui_DIR={sdk.as_posix()}/lib/cmake/cgpui"],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", timeout=45)
            self.assertIn("Checking components", result.stdout, result.stdout)
            if reject:
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertNotIn("Components accepted", result.stdout, result.stdout)
            else:
                self.assertEqual(result.returncode, 0, result.stdout)


class WidgetSDKConfig(InstalledSDKConfig):
    def test_grid_imports_only_its_dependency_then_combines_with_other_components(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS data_grid)
if(NOT TARGET cgpui::viewport OR NOT cgpui_data_grid_FOUND OR
   TARGET cgpui::dates OR TARGET cgpui::dock OR TARGET cgpui::devtools OR TARGET cgpui::ui_testing)
  message(FATAL_ERROR "Incorrect transitive imports")
endif()
get_target_property(grid cgpui::data_grid INTERFACE_LINK_LIBRARIES)
if(NOT grid STREQUAL "cgpui::viewport;cgpui::cgpui")
  message(FATAL_ERROR "Incorrect grid links: ${grid}")
endif()
find_package(cgpui CONFIG REQUIRED COMPONENTS dates dock devtools ui_testing viewport data_grid)
foreach(name IN ITEMS dates dock devtools ui_testing)
  get_target_property(links cgpui::${name} INTERFACE_LINK_LIBRARIES)
  if(NOT links STREQUAL "cgpui::cgpui")
    message(FATAL_ERROR "Incorrect dependencies: ${name} ${links}")
  endif()
endforeach()
""", tools=True)

    def test_viewport_carries_its_own_headers_without_ui(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS viewport)
get_target_property(links cgpui::viewport INTERFACE_LINK_LIBRARIES)
get_target_property(headers cgpui::viewport INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(features cgpui::viewport INTERFACE_COMPILE_FEATURES)
get_target_property(archive cgpui::viewport IMPORTED_LOCATION)
if(links OR NOT cgpui_viewport_FOUND OR TARGET cgpui::data_grid OR TARGET cgpui::dock OR
   TARGET cgpui::dates OR NOT "cxx_std_23" IN_LIST features OR
   NOT headers STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/Installed SDK/include" OR
   NOT archive STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/Installed SDK/lib/libcgpui_viewport.a")
  message(FATAL_ERROR "Viewport is not an independent imported library")
endif()
""")

    def test_optional_grid_with_missing_dependency_does_not_hide_dock(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS dock OPTIONAL_COMPONENTS data_grid)
if(NOT TARGET cgpui::dock OR NOT cgpui_dock_FOUND OR TARGET cgpui::data_grid OR cgpui_data_grid_FOUND)
  message(FATAL_ERROR "Damaged optional dependency mishandled")
endif()
""", missing="viewport")

    def test_grid_requires_both_archives(self):
        for missing in ("data_grid", "viewport"):
            with self.subTest(missing=missing):
                self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS data_grid)",
                               tools=True, missing=missing, reject=True)

    def test_tools_package_cannot_supply_widgets(self):
        self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS viewport)",
                       tools=True, widgets=False, reject=True)

    def test_refuse_widget_dependency_from_another_prefix(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS viewport)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/Installed SDK/" DESTINATION "${CMAKE_CURRENT_SOURCE_DIR}/Other")
set(cgpui_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Other/lib/cmake/cgpui")
find_package(cgpui CONFIG REQUIRED COMPONENTS data_grid)
""", reject=True)

    def test_preexisting_foreign_target_does_not_satisfy_grid_dependency(self):
        self.configure("""
set(foreign "${CMAKE_CURRENT_SOURCE_DIR}/libcgpui_viewport.a")
file(WRITE "${foreign}" "foreign archive")
add_library(cgpui::viewport STATIC IMPORTED)
set_target_properties(cgpui::viewport PROPERTIES IMPORTED_LOCATION "${foreign}")
find_package(cgpui CONFIG REQUIRED COMPONENTS data_grid)
""", reject=True)


if __name__ == "__main__":
    unittest.main()
