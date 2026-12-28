#include "inspector_structure.hpp"

using inspector_guard::check;

namespace {
void sample(const std::string& name, int limit, inspector_guard::Keys required) {
  const std::string path = "examples/sdk_consumer/widgets/" + name + ".cpp";
  const auto source = check(path, limit, required,
                            {"#include \"../", "CGPUI_SOURCE_ROOT", "assert(", "cgpui/prelude",
                             "cgpui/devtools/", "cgpui/testing/", "src/", "examples/"});
  // Only the combined consumer may depend on sibling widget headers.
  if (name == "workspace") return;
  for (const auto* other : {"dock", "dates", "viewport", "data_grid"}) {
    if (name != other && source.contains("cgpui/" + std::string(other) + "/"))
      throw std::runtime_error(path + " must not depend on " + other);
  }
}
} // namespace

int main() try {
  check("scripts/ci/sdk-package.py", 540,
        {"from sdk_package_widgets import", "widgets = widget_libraries(", "in consumer_files(args)",
         "--with-widgets", "components = optional_libraries(args, libraries)"},
        {"cgpui_dock", "cgpui_dates", "cgpui_viewport", "cgpui_data_grid", "shutil.copytree("});
  check("scripts/ci/sdk_package_components.py", 70,
        {"def consumer_files(", "widgets/CMakeLists.txt", "widgets/{case}.cpp"}, {"rglob("});
  check("scripts/ci/sdk_base.cmake", 25, {"NOT EXISTS", "IS_DIRECTORY", "IS_SYMLINK", "cgpui_FOUND FALSE"},
        {"find_library(", "add_library("});
  check("scripts/ci/sdk_package_widgets.py", 70,
        {"def widget_libraries(", "dependencies(root, args.platform)", "names.intersection(",
         "\"viewport\": (\"viewport\", ())", "\"data_grid\": (\"data-grid\", (\"viewport\", \"ui\"))",
         "\"dates\": (\"dates\", (\"ui\",))", "\"dock\": (\"dock\", (\"ui\",))"},
        {"import subprocess", "check_clean(", "def component_config(", "sdk_package_tools"});
  check("scripts/ci/windows-sdk-package.ps1", 140, {"$WithWidgets", "--with-widgets", "@componentArgs"});
  check("scripts/ci/linux-sdk-package.sh", 80, {"--with-widgets", "widget_arg:+-widgets"});
  check("scripts/ci/macos-sdk-output.sh", 65, {"--with-widgets", "widget_arg:+-widgets"});
  check("scripts/ci/macos-sdk-consumer.py", 120,
        {"--with-widgets", "CGPUI_SDK_TEST_WIDGETS=", "(*widgets, \"workspace\")"});
  check(".github/workflows/phase-j-desktop.yml", 360,
        {"sdk_widgets_config_fixture_test.py", "inputs.verify_optional_sdk",
         "macos-phase-j-release.sh arm64 --with-tools --with-widgets"});
  check("examples/sdk_consumer/CMakeLists.txt", 42,
        {"if(CGPUI_SDK_TEST_WIDGETS)", "include(widgets/CMakeLists.txt)"},
        {"cgpui::dock", "cgpui::dates", "cgpui::data_grid", "cgpui::viewport"});
  check("examples/sdk_consumer/widgets/CMakeLists.txt", 25,
        {"REQUIRED COMPONENTS dock dates data_grid viewport", "PRIVATE ${ARGN}", "add_test(",
         "cgpui_widget_sample(${part} cgpui::${part})",
         "cgpui_widget_sample(workspace cgpui::dock cgpui::dates cgpui::data_grid)"},
        {"target_include_directories(", "add_subdirectory(", "cgpui::cgpui", "cgpui::viewport",
         "cgpui::devtools", "cgpui::ui_testing"});
  sample("viewport", 35, {"cgpui/viewport/axis_index.hpp", "rows.restore(", "rows.visible("});
  sample("dates", 40, {"cgpui/dates/picker.hpp", "DateError::crosses_disabled", "picker.layout("});
  sample("dock", 45, {"cgpui/dock/host.hpp", "session.detach(", "session.restore("});
  sample("data_grid", 65, {"cgpui/data_grid/grid.hpp", "source.stale = true", "grid.selection()"});
  sample("workspace", 100, {"cgpui/dock/host.hpp", "cgpui/data_grid/grid.hpp", "cgpui/dates/picker.hpp",
                            "grid.set_query(", "session.restore(", "grid.selection()"});
  check("tests/ci/sdk_widgets_fixture_test.py", 155,
        {"SDK.stage_macos", "SDK.finalize", "widget_libraries(", "link_names", "sha256"});
  check("tests/ci/sdk_widgets_config_fixture_test.py", 155,
        {"REQUIRED COMPONENTS data_grid", "OPTIONAL_COMPONENTS data_grid", "INTERFACE_LINK_LIBRARIES",
         "IMPORTED_LOCATION", "missing=\"viewport\""});
  check("scripts/ci/sdk_consumer_stage.py", 120,
        {"def inputs(", ".last-result.json", "validate_sdk_headers(", "PACKER.copy_libraries(",
         "ARCHIVE.write_zip(", "ARCHIVE.write_tar_gz("},
        {"check_clean(", "finalize(", "release-manifest", "mock.patch("});
  check("scripts/ci/sdk_consumer_cases.py", 50,
        {"def link_orders(", "tools-widgets", "sdk_workspace_consumer", "sdk_viewport_consumer"},
        {"sdk_package_widgets", "sdk_package_tools"});
  check("scripts/ci/sdk_consumer_links.py", 100,
        {"def audit_links(", "commandFragments", "link_orders(",
         "def calendar_members("},
        {"subprocess", "write_text("});
  check("scripts/ci/sdk_consumer_matrix.py", 145,
        {"audit_links(", "checked_cases(", "codemodel-v2", "--no-tests=error", "same_hash_as_first"},
        {"copytree(", "add_library(", "sdk-package.py"});
  check("tests/ci/sdk_consumer_links_fixture_test.py", 150, {"audit_links(", "foreign", "duplicate"});
  check("tests/ci/sdk_consumer_matrix_fixture_test.py", 110, {"relocate(", "checked_cases(", "inputs("});
  check("scripts/ci/sdk_consumer_compare.py", 155,
        {"def compare(", "def inventory(", "def difference(", "pe_parts(", "file_sections", "link_orders("},
        {"import subprocess", "copytree(", "write_text("});
  check("tests/ci/sdk_consumer_compare_fixture_test.py", 150,
        {"def test_elf_bss", "limit + 1", "compare(", "added_imports"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
