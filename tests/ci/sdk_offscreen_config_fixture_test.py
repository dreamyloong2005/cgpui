"""Configure only: relocated placeholders, no compiler, renderer or SDK build."""

from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_offscreen_fixture_test import PACKER, ROOT


@unittest.skipUnless(shutil.which("cmake"), "cmake not installed")
class OffscreenConfig(unittest.TestCase):
    def configure(self, body, platform="linux", missing=None, reject=False):
        with TemporaryDirectory(prefix="SDK offscreen ") as tmp:
            path = Path(tmp)
            stage = path / "stage"
            (stage / "lib").mkdir(parents=True)
            (stage / "include").mkdir()
            args = SimpleNamespace(repo_root=ROOT, platform=platform, with_offscreen=True)
            base = PACKER.link_order(ROOT, platform)
            extra = PACKER.optional_libraries(args, base)
            windows = platform == "windows"
            for item in base + extra:
                name = item["name"]
                item["path"] = f"lib/{name}.lib" if windows else f"lib/lib{name}.a"
                if item.get("component") != missing or missing is None:
                    (stage / item["path"]).touch()
            PACKER.write_cmake(stage, "0.1.0", platform, "release", "MD" if windows else None, base, [], extra)
            prefix = stage.rename(path / "Installed SDK")
            (path / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.21)
project(Probe LANGUAGES NONE)
set(CMAKE_SIZEOF_VOID_P 8)
find_package(cgpui CONFIG REQUIRED)
if(TARGET cgpui::scene_pass OR TARGET cgpui::mesh_pass OR TARGET cgpui::native_pass)
  message(FATAL_ERROR "Default imported an optional target")
endif()
message(STATUS "Checking offscreen")
""" + body, encoding="utf-8")
            result = subprocess.run(["cmake", "-S", path, "-B", path / "build",
                                     f"-Dcgpui_DIR={prefix.as_posix()}/lib/cmake/cgpui"],
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                    errors="replace", timeout=45)
            self.assertIn("Checking offscreen", result.stdout, result.stdout)
            self.assertEqual(result.returncode == 0, not reject, result.stdout)

    def test_graph_needs_mesh_but_not_sampler_compute_or_scene(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS render_graph)
if(NOT TARGET cgpui::mesh_pass OR TARGET cgpui::compute OR TARGET cgpui::image_filter OR TARGET cgpui::scene_pass)
  message(FATAL_ERROR "Unexpected graph dependency")
endif()
get_target_property(links cgpui::render_graph INTERFACE_LINK_LIBRARIES)
if(NOT links STREQUAL "cgpui::mesh_pass;cgpui::cgpui")
  message(FATAL_ERROR "Incorrect graph links")
endif()
find_package(cgpui CONFIG REQUIRED COMPONENTS scene_gltf render_graph)
if(NOT TARGET cgpui::scene3d OR NOT TARGET cgpui::scene_pass OR TARGET cgpui::native_pass)
  message(FATAL_ERROR "Unexpected model dependency")
endif()
""", missing="compute")

    def test_no_implicit_inline_adapter_or_cross_backend(self):
        for backend, platform in (("dx12", "windows"), ("vulkan", "linux")):
            self.configure(f"""
find_package(cgpui CONFIG REQUIRED COMPONENTS external_{backend})
if(NOT TARGET cgpui::native_pass OR TARGET cgpui::native_vulkan OR TARGET cgpui::native_dx12)
  message(FATAL_ERROR "External images require no inline adapter")
endif()
get_target_property(links cgpui::external_{backend} INTERFACE_LINK_LIBRARIES)
if(NOT links STREQUAL "cgpui::native_pass")
  message(FATAL_ERROR "Unexpected adapter interface")
endif()
""", platform, missing=f"native_{backend}")
        self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS external_dx12)", reject=True)

    def test_missing_or_foreign_dependencies_do_not_publish_partial_closures(self):
        self.configure("""
find_package(cgpui CONFIG REQUIRED COMPONENTS image_filter OPTIONAL_COMPONENTS external_vulkan native_vulkan)
if(cgpui_external_vulkan_FOUND OR TARGET cgpui::external_vulkan OR TARGET cgpui::native_vulkan OR
   TARGET cgpui::native_pass OR NOT TARGET cgpui::image_filter)
  message(FATAL_ERROR "Partial adapter closure")
endif()
""", missing="native_pass")
        self.configure("find_package(cgpui CONFIG REQUIRED COMPONENTS external_vulkan)",
                       missing="native_pass", reject=True)
        self.configure("""
add_library(cgpui::native_pass STATIC IMPORTED)
set_target_properties(cgpui::native_pass PROPERTIES IMPORTED_LOCATION "/other/libcgpui_native_pass.a")
find_package(cgpui CONFIG REQUIRED COMPONENTS external_vulkan)
""", reject=True)


if __name__ == "__main__":
    unittest.main()
