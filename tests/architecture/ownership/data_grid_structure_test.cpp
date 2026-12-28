#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& path, int lines = 0) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  std::string value(std::istreambuf_iterator<char>{input}, {});
  if (value.empty() || (lines && std::ranges::count(value, '\n') > lines))
    throw std::runtime_error(path);
  return value;
}
} // namespace

int main() {
  try {
    for (const auto* package : {"core", "ui", "app", "renderer", "dock", "devtools"}) {
      const auto file = read("packages/" + std::string(package) + "/mcpp.toml");
      if (file.contains("cgpui.data-grid") || file.contains("cgpui.viewport")) return 1;
    }
    if (read("include/cgpui/prelude.hpp").contains("data_grid/") ||
        read("examples/component_lab/mcpp.toml").contains("cgpui.data-grid")) return 2;
    const auto headers = read("tests/header_cleanliness/mcpp.toml");
    const auto targets = read("scripts/ci/architecture-header-targets.txt");
    for (const auto* leaf : {"grid", "source", "cell", "pages", "editor", "edits", "tsv"}) {
      const auto path = "cgpui/data_grid/" + std::string(leaf) + ".hpp";
      const auto file = read("include/" + path, 95);
      if (file.contains("internal.hpp") || file.contains("src/") ||
          file.contains(" { return ") || file.contains("windows.h")) return 3;
      const auto suffix = std::string(leaf) == "grid" ? "" : "_" + std::string(leaf);
      const auto check = "data_grid" + suffix + "_header_cleanliness.cpp";
      if (!headers.contains(check) || !targets.contains(check) ||
          !read("tests/header_cleanliness/" + check, 5).contains(path)) return 9;
      if ((std::string(leaf) == "edits" || std::string(leaf) == "pages" ||
           std::string(leaf) == "tsv") && file.contains("cgpui/ui/")) return 10;
    }
    const auto axis = read("include/cgpui/viewport/axis_index.hpp", 95);
    if (axis.contains("internal.hpp") || axis.contains("src/") ||
        axis.contains(" { return ") || axis.contains("windows.h")) return 3;
    for (const auto* unit : {"grid", "track", "selection", "layout", "fetch", "input", "keyboard", "semantics", "paint",
                             "updates", "pages", "pages_read", "editor", "editor_input", "edits", "tsv"}) {
      const auto code = read("src/data_grid/" + std::string(unit) + ".cpp", 160);
      if (code.contains("examples/") || code.contains("cgpui/prelude") ||
          code.contains("windows.h")) return 4;
    }
    const auto keyboard = read("src/data_grid/keyboard.cpp", 100);
    const auto semantics = read("src/data_grid/semantics.cpp", 100);
    if (!keyboard.contains("DataGrid::State::keyboard(") || !keyboard.contains("toggle_sort(") ||
        !read("src/data_grid/input.cpp").contains("s.toggle_sort(") ||
        !semantics.contains("DataGrid::append_elements(") || !semantics.contains("s.summary()") ||
        semantics.contains("source.") || semantics.contains("PaintList") ||
        read("src/data_grid/paint.cpp").contains("WidgetTreeBuilder")) return 14;
    for (const auto* path : {"include/cgpui/viewport/axis_index.hpp", "src/viewport/axis_index.cpp",
                              "packages/viewport/mcpp.toml"}) {
      const auto code = read(path, 155);
      if (code.contains("cgpui/ui") || code.contains("cgpui.ui") || code.contains("data_grid")) return 5;
    }
    if (!read("src/data_grid/grid_internal.hpp", 95).contains("AxisIndex axis") ||
        !read("packages/data_grid/mcpp.toml").contains("cgpui.viewport") ||
        !read("examples/data_grid/mcpp.toml").contains("targets.lab_data_grid") ||
        !read("examples/data_grid/scene.cpp").contains("make_billion(") ||
        !read("tests/viewport/mcpp.toml").contains("axis_test.cpp")) return 6;
    const auto example = read("examples/data_grid/mcpp.toml");
    if (!example.contains("targets.lab_grid_ledger") || !example.contains("ledger_main.cpp") ||
        !read("src/data_grid/editor_internal.hpp", 65).contains("TextModel") ||
        !read("src/data_grid/pages_internal.hpp", 65).contains("GridPageRequest")) return 11;
    for (const auto* file : {"ledger.cpp", "ledger_source.cpp", "ledger_scene.cpp",
                             "ledger_input.cpp", "ledger_tasks.cpp", "ledger_clipboard.cpp"}) {
      if (!example.contains(file) ||
          read("examples/data_grid/" + std::string(file), 160).contains("src/data_grid/")) return 12;
    }
    const auto tasks = read("examples/data_grid/ledger_tasks.cpp");
    if (!tasks.contains("tasks_ = main.create_task_group()") ||
        !tasks.contains("LedgerScene::~LedgerScene()") || !tasks.contains("tasks_.retire()") ||
        !tasks.contains("tasks_.forget_completed_tasks()") || tasks.contains("tasks_mutex_") ||
        tasks.contains("task_group_store_") ||
        !read("tests/data_grid/ledger_scene_test.cpp").contains("task_group_count")) return 13;
    const auto suite = read("tests/data_grid/mcpp.toml");
    for (const auto* file : {"grid_test.cpp", "source_test.cpp", "interaction_test.cpp", "keyboard_test.cpp",
                             "reuse_test.cpp", "targets.lab_grid_probe", "targets.lab_ledger_probe",
                             "ledger_native.cpp", "ledger_test.cpp", "ledger_scene_test.cpp",
                             "pages_test.cpp", "editor_test.cpp", "edits_test.cpp", "tsv_test.cpp",
                             "editor_clipboard_test.cpp", "ledger_clipboard_test.cpp", "updates_test.cpp"})
      if (!suite.contains(file)) return 7;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 8;
  }
  return 0;
}
