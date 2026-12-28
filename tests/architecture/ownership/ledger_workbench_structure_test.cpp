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
  std::string text(std::istreambuf_iterator<char>{file}, {});
  if (text.empty() || (budget && std::ranges::count(text, '\n') > budget))
    throw std::runtime_error("Missing or oversized: " + path);
  return text;
}
} // namespace

int main() try {
  const auto root = read("mcpp.toml");
  const auto host = read("examples/ledger_workbench/mcpp.toml");
  if (!root.contains("examples/ledger_workbench") || !root.contains("tests/ledger_workbench") ||
      !host.contains("targets.lab_ledger_workbench")) return 1;
  for (const auto* dep : {"cgpui.example-dock", "cgpui.example-data-grid", "cgpui.dates"})
    if (!host.contains(dep)) return 2;
  for (const std::string name : {"dock", "data_grid", "dates"}) {
    const auto package = read("packages/" + name + "/mcpp.toml");
    const auto sample = read("examples/" + name + "/mcpp.toml");
    for (const auto& manifest : {package, sample}) {
      if (manifest.contains("cgpui.example-") || manifest.contains("ledger_workbench") ||
          (name != "dock" && manifest.contains("cgpui.dock")) ||
          (name != "dates" && manifest.contains("cgpui.dates")) ||
          (name != "data_grid" && manifest.contains("cgpui.data-grid"))) return 3;
    }
  }
  for (const std::string unit : {"input", "panels", "paint", "period", "main"}) {
    const auto name = unit + ".cpp";
    const auto file = read("examples/ledger_workbench/" + name, 140);
    if (!host.contains(name) || file.contains("src/") || file.contains("windows.h") ||
        file.contains("xcb/") || file.contains("AppKit/")) return 4;
    if (unit == "period" && (file.contains("picker.hpp") || file.contains("Workspace"))) return 5;
  }
  const auto contract = read("examples/dock/content.hpp", 55);
  const auto panels = read("examples/ledger_workbench/panels.hpp", 70);
  if (contract.contains("dates/") || contract.contains("data_grid/") ||
      !panels.contains("dock::Content") || panels.contains(" { return ") ||
      read("examples/data_grid/ledger_source.cpp", 130).contains("dates/") ||
      !read("src/ui/window.cpp", 120).contains("invoke_window_callback") ||
      read("include/cgpui/app/window.hpp", 100).contains("ledger")) return 6;
  const auto tests = read("tests/ledger_workbench/mcpp.toml");
  for (const auto* test : {"period_test.cpp", "filter_test.cpp", "transfer_test.cpp",
                           "routing_test.cpp", "ime_routing_test.cpp", "native.cpp"})
    if (!tests.contains(test) || read("tests/ledger_workbench/" + std::string(test)).empty()) return 7;
  if (!tests.contains("targets.lab_workbench_probe")) return 8;
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 9;
}
