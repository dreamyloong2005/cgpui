#include "inspector_structure.hpp"

using inspector_guard::check;

namespace {
void sample(const std::string& name, int limit, inspector_guard::Keys required) {
  const auto path = "examples/sdk_consumer/content/" + name;
  const auto source = check(path, limit, required,
      {"../", "CGPUI_SOURCE_ROOT", "assert(", "cgpui/prelude", "src/", "examples/",
       "cgpui/devtools/", "cgpui/testing/", "cgpui/dock/", "cgpui/data_grid/"});
  if (name == "notebook.cpp") return;
  const bool chart = name == "charts.cpp" || name == "telemetry.hpp";
  const bool notes = name == "markdown.cpp" || name == "notes.hpp";
  if ((!chart && (source.contains("cgpui/charts/") || source.contains("telemetry.hpp"))) ||
      (!notes && (source.contains("cgpui/markdown/") || source.contains("notes.hpp"))) ||
      (name != "raster.cpp" && source.contains("cgpui/raster/")))
    throw std::runtime_error(path + " must consume only its own component");
}
} // namespace

int main() try {
  check("examples/sdk_consumer/CMakeLists.txt", 42,
        {"if(CGPUI_SDK_TEST_CONTENT)", "include(content/CMakeLists.txt)"},
        {"cgpui::raster", "cgpui::charts", "cgpui::markdown"});
  check("examples/sdk_consumer/content/CMakeLists.txt", 25,
        {"REQUIRED COMPONENTS charts markdown raster", "PRIVATE ${ARGN}", "add_test(",
         "cgpui_content_sample(${part} cgpui::${part})",
         "cgpui_content_sample(notebook cgpui::charts cgpui::markdown)"},
        {"target_include_directories(", "add_subdirectory(", "cgpui::cgpui", "cgpui::raster",
         "cgpui::devtools", "cgpui::ui_testing"});
  sample("telemetry.hpp", 40, {"cgpui/charts/series.hpp", "1'000'000", "quiet_NaN()", "series.append("});
  sample("notes.hpp", 40, {"cgpui/markdown/document.hpp", "fresh.reset(", "reference.kind"});
  sample("charts.cpp", 100, {"cgpui/charts/chart.hpp", "Sampling::full", "demo::spike",
                             "demo::gap_end", "chart.paint(", "bitmap.pixels", "list.image_uploads().empty()"});
  sample("markdown.cpp", 60, {"cgpui/markdown/editor.hpp", "10'000", "doc.parsed_blocks()",
                              "editor.undo()", "editor.redo()", "demo::matches(", "editor.move("});
  sample("raster.cpp", 60, {"cgpui/raster/batch.hpp", "surface.reset(", "surface.triangle(",
                            "surface.line(", "surface.dot(", "bitmap.pixels"});
  sample("notebook.cpp", 100, {"cgpui/charts/chart.hpp", "cgpui/markdown/editor.hpp", "peak->index",
                               "chart.viewport().show(", "editor.replace(", "series.append(",
                               "chart.metrics().builds", "editor.undo()", "demo::matches("});
  check("scripts/ci/sdk_package_content.py", 85,
        {"def content_libraries(", "charts", "markdown", "raster"},
        {"import subprocess", "check_clean(", "def component_config("});
  check("scripts/ci/sdk-package.py", 540,
        {"from sdk_package_content import", "content = content_libraries(", "--with-content"},
        {"cgpui_charts", "cgpui_markdown", "cgpui_raster"});
  check("scripts/ci/sdk_package_components.py", 85,
        {"def consumer_files(", "content/CMakeLists.txt"}, {"rglob("});
  check("scripts/ci/sdk_consumer_cases.py", 65,
        {"sdk_notebook_consumer", "sdk_charts_consumer", "sdk_markdown_consumer", "sdk_raster_consumer"},
        {"sdk_package_content"});
  check("scripts/ci/sdk_consumer_inventory.py", 65,
        {"def check_install(", "content/notes.hpp", "content/telemetry.hpp", "cgpui::raster"},
        {"sdk_package_", "import subprocess", "write_text("});
  check("scripts/ci/sdk_consumer_matrix.py", 145,
        {"check_install(", "CGPUI_SDK_TEST_CONTENT=", "args.with_content", "schema_version=2", "content_members("});
  check("scripts/ci/sdk_consumer_content.py", 70,
        {"archive_members(", "cgpui_charts", "\"label\"", "tick_label", "keyboard_pick", "keyboard_brush",
         "runtime_", "text_grapheme"},
        {"sdk_package_", "import subprocess"});
  check("scripts/ci/sdk_consumer_compare.py", 155, {"check_install(", "LEGACY", "VARIANTS"});
  check("tests/ci/sdk_content_fixture_test.py", 110, {"stage(", "SDK.optional_libraries(", "sha256"});
  check("tests/ci/sdk_content_config_fixture_test.py", 100,
        {"REQUIRED COMPONENTS charts", "OPTIONAL_COMPONENTS charts", "INTERFACE_LINK_LIBRARIES"});
  check("tests/ci/sdk_content_matrix_fixture_test.py", 125, {"audit_links(", "compare(", "notebook"});
  check("tests/ci/sdk_content_members_fixture_test.py", 90,
        {"content_members(", "workspace_destination", "compact_upload", "text_grapheme", "line_index",
         "cgpui_charts:label", "sdk_notebook_consumer", "keyboard_pick", "keyboard_brush"},
        {"audit_links(", "compare(", "_MARKDOWN_MODEL"});
  check("scripts/ci/windows-sdk-package.ps1", 140, {"$WithContent", "--with-content"});
  check("scripts/ci/linux-sdk-package.sh", 80, {"--with-content", "content_arg:+-content"});
  check("scripts/ci/macos-sdk-output.sh", 65, {"--with-content", "content_arg:+-content"});
  check("scripts/ci/macos-sdk-consumer.py", 120,
        {"--with-content", "CGPUI_SDK_TEST_CONTENT=", "(*content, \"notebook\")"});
  check(".github/workflows/phase-j-desktop.yml", 360,
        {"sdk_content_fixture_test.py", "sdk_content_config_fixture_test.py", "sdk_content_matrix_fixture_test.py",
         "sdk_content_members_fixture_test.py",
         "macos-phase-j-release.sh arm64 --with-tools --with-widgets --with-content"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
