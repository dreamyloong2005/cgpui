#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("scripts/ci/sdk_package_offscreen.py", 85,
        {"def offscreen_libraries(", "dependencies(root, args.platform)", "native-pass", "external-vulkan",
         "external-dx12", "render-graph", "mesh-pass", "scene-gltf", "native-metal", "external-metal"},
        {"import subprocess", "check_clean(", "def component_config(", "sdk_offscreen_audit",
         "\"native-metal\":", "\"external-metal\":"});
  check("scripts/ci/sdk_package_artifacts.py", 55,
        {"def current_result(", "def require_artifacts(", "data[\"artifacts\"]", "finishedAt", "expected.resolve()",
         "hello-window/hello_window", "example-workbench/example_workbench", "with_demo"},
        {"glob(", "st_mtime", "import subprocess"});
  check("scripts/ci/sdk-package.py", 540,
        {"offscreen = offscreen_libraries(", "--with-offscreen", "current_result(", "require_artifacts("},
        {"cgpui_render_graph", "cgpui_mesh_pass", "cgpui_native_vulkan"});
  check("scripts/ci/sdk_package_components.py", 85, {"offscreen/CMakeLists.txt", "offscreen/main.cpp"}, {"rglob("});
  check("scripts/ci/windows-sdk-package.ps1", 140, {"$WithOffscreen", "--with-offscreen", "@componentArgs"});
  check("scripts/ci/linux-sdk-package.sh", 80, {"--with-offscreen", "offscreen_arg:+-offscreen"});
  check("scripts/ci/macos-sdk-output.sh", 65, {}, {"--with-offscreen"});
  check("examples/sdk_consumer/CMakeLists.txt", 42, {}, {"offscreen", "cgpui::render_graph"});
  check("examples/sdk_consumer/offscreen/CMakeLists.txt", 75,
        {"NO_DEFAULT_PATH", "REQUIRED COMPONENTS", "PRIVATE cgpui::${part}", "add_test(",
         "graph_pipeline render_graph image_filter compute", "vulkan_interop native_vulkan external_vulkan",
         "dx12_interop native_dx12 external_dx12"},
        {"target_include_directories(", "add_subdirectory(", "cgpui::cgpui", "find_library("});
  check("examples/sdk_consumer/offscreen/main.cpp", 150,
        {"ScenePass::create", "scene3d::load_gltf", "ImageFilter::create", "MeshProgram::load",
         "ComputeProgram::load", "graph.compile", "make_vulkan_external_image", "make_dx12_external_image",
         "dx12_producer_queue("},
        {"../", "src/", "examples/", "cgpui/prelude", "CGPUI_SOURCE_ROOT", "assert(", "create_renderer("});
  check("scripts/ci/sdk_offscreen_audit.py", 105,
        {"def check_install(", "check_base_install(", "def link_orders(", "graph_pipeline", "_interop",
         "native_metal", "external_metal", "variant == COMBINED", "bin/hello_window", "bin/example_workbench"},
        {"sdk_package_", "sdk-package", "import subprocess", "\"native_metal\":", "\"external_metal\":"});
  check("scripts/ci/sdk_offscreen_matrix.py", 115,
        {"with_offscreen=True", "check_install(", "standalone=link_orders", "def compare(", "direct_imports",
         "archive_members(", "offscreen_members", "offscreen.json", "vulkan_producer", "dx12_producer", "factory pulled"},
        {"add_library(", "sdk-package.py", "finalize(", "check_clean(", "import subprocess"});
  check("scripts/ci/sdk_consumer_cases.py", 50, {}, {"offscreen", "native_vulkan", "render_graph"});
  check("scripts/ci/sdk_zip_trial.py", 105,
        {"inventory(original, receipt, ZIP_STORED)", "inventory(check, receipt, ZIP_DEFLATED)", "compresslevel=9",
         "destination.open(\"xb\")", "archive_sha256", "zlib.ZLIB_RUNTIME_VERSION"},
        {"extractall(", "check_clean(", "release-manifest", "import subprocess"});
  check("tests/ci/sdk_zip_trial_fixture_test.py", 120,
        {"test_refuse_overwrite", "test_receipt_drift", "test_corruption_even_with_updated_archive_digest"});
  check("tests/ci/sdk_offscreen_fixture_test.py", 125, {"test_reject_reverse_edges_and_graph_drift", "VARIANTS"});
  check("scripts/ci/sdk_full_install.py", 125,
        {"artifact_sources(", "full=True", "check_files(", "variant=COMBINED", "consume_images(",
         "standalone=offscreen_orders", "loaded(", "full-install.json", "archive_sha256", "check_order("},
        {"import subprocess", "finalize(", "check_clean(", "copytree(", "phase_g=True", "write_cmake("});
  check("tests/ci/sdk_full_install_fixture_test.py", 120,
        {"test_all_consumers_share_one_relocated_installation", "test_reject_stale_artifact_or_header"});
  check("tests/ci/sdk_offscreen_artifacts_fixture_test.py", 125,
        {"test_recheck_before_copying", "local.inputs(", "test_full_install_requires_both_demos"});
  check("tests/ci/sdk_offscreen_config_fixture_test.py", 125, {"test_graph_needs_mesh_but_not_sampler_compute_or_scene"});
  check("tests/ci/sdk_offscreen_audit_fixture_test.py", 125,
        {"check_install(", "link_orders(", "test_exact_inventory_including_combined", "variant=COMBINED"});
  check("tests/ci/sdk_offscreen_metal_fixture_test.py", 65,
        {"test_default_graph_rejects_adapter_by_target_or_package",
         "test_headers_allowed_but_archives_and_components_rejected", "optional_libraries(", "check_install(",
         "link_orders("}, {"import subprocess"});
  check("tests/ci/sdk_offscreen_matrix_fixture_test.py", 125, {"audit_orders(", "compare(", "loaded("});
  check("tests/ci/sdk_offscreen_wrappers_fixture_test.py", 100, {"test_both_clean_checks_precede_packaging"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
