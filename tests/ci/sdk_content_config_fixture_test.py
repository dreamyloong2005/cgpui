"""CMake imports from a relocated SDK with optional content archives."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_widgets_config_fixture_test import InstalledSDKConfig


class ContentSDKConfig(InstalledSDKConfig):
    def test_charts_transitively_imports_raster_before_the_base(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS charts)
if(NOT TARGET cgpui::raster OR NOT cgpui_charts_FOUND OR NOT cgpui_raster_FOUND OR
   TARGET cgpui::markdown OR TARGET cgpui::data_grid OR TARGET cgpui::devtools)
  message(FATAL_ERROR "Wrong transitive imports")
endif()
get_target_property(links cgpui::charts INTERFACE_LINK_LIBRARIES)
if(NOT links STREQUAL "cgpui::raster;cgpui::cgpui")
  message(FATAL_ERROR "Incorrect chart links: ${links}")
endif()
find_package(cgpui CONFIG REQUIRED COMPONENTS markdown charts dock devtools)
foreach(name IN ITEMS markdown raster dock devtools)
  get_target_property(deps cgpui::${name} INTERFACE_LINK_LIBRARIES)
  if(NOT deps STREQUAL "cgpui::cgpui")
    message(FATAL_ERROR "Incorrect links for ${name}: ${deps}")
  endif()
endforeach()
""", content=True, tools=True)

    def test_markdown_does_not_need_raster_or_publish_partial_chart_targets(self):
        for missing in ("charts", "raster"):
            with self.subTest(missing=missing):
                self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS markdown OPTIONAL_COMPONENTS charts)
if(NOT TARGET cgpui::markdown OR NOT cgpui_markdown_FOUND OR cgpui_charts_FOUND OR
   TARGET cgpui::raster OR TARGET cgpui::charts)
  message(FATAL_ERROR "Incomplete optional chart import")
endif()
""", content=True, widgets=False, missing=missing)

    def test_no_reverse_dependency_on_charts(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS raster)
if(NOT TARGET cgpui::raster OR TARGET cgpui::charts OR TARGET cgpui::markdown)
  message(FATAL_ERROR "Raster imported its consumers")
endif()
""", widgets=False, content=True, missing="charts")

    def test_required_chart_cannot_borrow_a_foreign_raster(self):
        self.configure("""
add_library(cgpui::raster STATIC IMPORTED)
set_target_properties(cgpui::raster PROPERTIES IMPORTED_LOCATION "/other/libcgpui_raster.a")
find_package(cgpui CONFIG REQUIRED COMPONENTS charts)
""", content=True, reject=True)

    def test_required_missing_components_are_refused(self):
        for part in ("charts", "markdown", "raster"):
            with self.subTest(part=part):
                self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS " + part + ")",
                               tools=True, reject=True)
        self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS charts)",
                       content=True, missing="raster", reject=True)


if __name__ == "__main__":
    unittest.main()
