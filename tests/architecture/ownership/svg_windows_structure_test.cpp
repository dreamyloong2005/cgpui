#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& name, int limit = 0) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / name);
  std::string text(std::istreambuf_iterator<char>{input}, {});
  if (text.empty() || (limit && std::ranges::count(text, '\n') + !text.ends_with('\n') > limit))
    throw std::runtime_error("Missing or oversized: " + name);
  return text;
}

void windows() {
  const std::string root = "tests/performance/svg_windows/";
  const auto manifest = read(root + "mcpp.toml", 45);
  if (!read("mcpp.toml").contains("\"tests/performance/svg_windows\"") ||
      !manifest.contains("sources = [\"window.cpp\", \"trace.cpp\"]") ||
      !manifest.contains("discover = [\"source_test.cpp\"]") ||
      !manifest.contains("[targets.lab_bitmap_window]") || !manifest.contains("main = \"bitmap.cpp\"") ||
      !manifest.contains("[targets.lab_svg_window]") || !manifest.contains("main = \"vector.cpp\""))
    throw std::runtime_error("Expected independent native window programs and a pixel equivalence test");
  for (const auto* file : {"bitmap.cpp", "bitmap_source.hpp", "source.hpp", "window.cpp", "trace.hpp", "trace.cpp"}) {
    const auto text = read(root + file, 145);
    for (const auto* term : {"vector_source.hpp", "rasterize_svg", "svg_rasterization", "src/renderer", "src/ui"})
      if (text.contains(term)) throw std::runtime_error(std::string(file) + " includes " + term);
  }
  if (!read(root + "vector.cpp", 15).contains("vector_source.hpp") ||
      !read(root + "vector_source.hpp", 45).contains("cgpui::rasterize_svg(") ||
      !read(root + "source_test.cpp", 75).contains("make_bitmap("))
    throw std::runtime_error("Missing real SVG positive control");
}

void coverage() {
  const std::string tools = "scripts/ci/size_tools/";
  if (!read("scripts/ci/svg_windows.py", 130).contains("svg_stage.stage(") ||
      !read(tools + "svg_stage.py", 135).contains("verify_relink(") ||
      !read(tools + "svg_native.py", 140).contains("readback("))
    throw std::runtime_error("Expected native launch, link checks and pixel checks");
  for (const auto* module : {"svg_trace", "svg_pairs"})
    if (read(tools + module + ".py", 140).contains("subprocess"))
      throw std::runtime_error("Analysis should not launch processes");
  if (!read(tools + "svg_launch.py", 90).contains("QueryPerformanceCounter") ||
      !read(tools + "svg_targets.py", 35).contains("def targets("))
    throw std::runtime_error("Expected launch clock and shared program inventory");
  for (const auto* unit : {"pairs", "windows", "stage", "launch", "elf", "elf_symbols", "elf_stage"})
    read(std::string("tests/ci/studio_") + unit + "_test.py", 155);
}

void elf() {
  const std::string tools = "scripts/ci/size_tools/svg_elf_";
  if (!read("scripts/ci/svg_linux.py", 135).contains("readback(") ||
      !read(tools + "build.py", 115).contains("scripts/dev/build.sh") ||
      !read(tools + "link.py", 135).contains("--gc-sections") ||
      !read(tools + "symbols.py", 145).contains("addr2line"))
    throw std::runtime_error("Expected separate ELF build, link, symbols and native runner");
  for (const auto* unit : {"graph", "size"})
    if (read(tools + unit + ".py", 135).contains("subprocess"))
      throw std::runtime_error("ELF graph and file analysis should not launch programs");
}
} // namespace

int main() try {
  windows();
  coverage();
  elf();
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
