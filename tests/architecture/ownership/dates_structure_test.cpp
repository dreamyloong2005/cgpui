#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& path, int budget = 0) {
  std::ifstream file(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  std::string value(std::istreambuf_iterator<char>{file}, {});
  if (value.empty() || (budget && std::ranges::count(value, '\n') > budget))
    throw std::runtime_error("missing or oversized: " + path);
  return value;
}

void independent(const std::string& file) {
  for (auto token : {"cgpui/ui/", "windows.h", "system_clock", "time_zone", "localtime(",
                     "mktime(", "gmtime(", "std::time("})
    if (file.contains(token)) throw std::runtime_error(std::string("date value depends on ") + token);
}
} // namespace

int main() try {
  const auto root = read("mcpp.toml");
  for (const auto* path : {"packages/dates", "examples/dates", "tests/dates"})
    if (!root.contains(path)) return 1;
  for (const auto* name : {"core", "ui", "renderer", "app", "dock", "data_grid", "viewport"})
    if (read("packages/" + std::string(name) + "/mcpp.toml").contains("cgpui.dates")) return 2;
  const auto package = read("packages/dates/mcpp.toml");
  if (!package.contains("../../src/dates/*.cpp") || !package.contains("cgpui.ui") ||
      package.contains("cgpui.data-grid") || package.contains("cgpui.dock") ||
      read("include/cgpui/prelude.hpp").contains("dates/") ||
      read("examples/component_lab/mcpp.toml").contains("cgpui.dates")) return 3;
  const auto checks = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string name : {"civil", "selection", "picker"}) {
    const auto path = "cgpui/dates/" + name + ".hpp";
    const auto leaf = read("include/" + path, 85);
    if (leaf.contains("internal.hpp") || leaf.contains("src/") ||
        leaf.contains(" { return ") || leaf.contains("windows.h")) return 4;
    if (name != "picker") independent(leaf);
    const auto test = "dates_" + name + "_header_cleanliness.cpp";
    if (!checks.contains(test) || !ci.contains(test) ||
        !read("tests/header_cleanliness/" + test, 5).contains(path)) return 5;
  }
  for (const std::string unit : {"civil", "format", "selection", "picker", "field", "field_input",
                                 "layout", "labels", "semantics", "paint", "edit", "input"}) {
    const auto source = read("src/dates/" + unit + ".cpp", 155);
    if (source.contains("data_grid/") || source.contains("examples/") ||
        source.contains("cgpui/prelude") || source.contains("windows.h")) return 6;
    if (unit == "civil" || unit == "format" || unit == "selection") independent(source);
    // Headless calendar layout must not pull the interactive editor's object
    // graph into the final executable through localized navigation labels.
    if ((unit == "picker" || unit == "layout") &&
        (source.contains("editor->") || source.contains("status()") || source.contains("caption()"))) return 10;
    if (unit == "picker" && !source.contains("DatePicker::State::local(")) return 11;
    if (unit == "labels" && (!source.contains("editor->composing()") ||
                             source.contains("DatePicker::State::local("))) return 12;
  }
  if (!read("src/dates/field_internal.hpp", 85).contains("TextModel") ||
      !read("src/dates/picker_internal.hpp", 95).contains("DateSelection") ||
      !read("examples/dates/mcpp.toml").contains("targets.lab_dates") ||
      !read("examples/dates/scene.cpp", 150).contains("make_dates(")) return 7;
  const auto tests = read("tests/dates/mcpp.toml");
  for (const auto* name : {"civil_test.cpp", "selection_test.cpp", "picker_test.cpp",
                           "input_test.cpp", "calendar_test.cpp", "timezone_test.cpp",
                           "clipboard_reentry_test.cpp", "targets.lab_dates_probe"})
    if (!tests.contains(name)) return 8;
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 9;
}
