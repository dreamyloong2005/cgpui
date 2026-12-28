#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& name, int limit) {
  std::ifstream file(std::filesystem::path(CGPUI_SOURCE_ROOT) / name);
  std::string text(std::istreambuf_iterator<char>{file}, {});
  if (text.empty() || std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error("Missing or oversized: " + name);
  return text;
}

std::string module(const std::string& name, const std::string& required, int limit = 145) {
  const auto text = read("scripts/ci/size_tools/studio_elf_" + name + ".py", limit);
  if (!text.contains(required)) throw std::runtime_error("Missing Studio ELF responsibility: " + name);
  return text;
}

void check_experiment() {
  const auto cli = read("scripts/ci/studio_linux.py", 120);
  for (const auto* call : {"prepare(", "compile_clean(", "stage(", "exercise(", "compare("})
    if (!cli.contains(call)) throw std::runtime_error("Incomplete Studio trial");
  for (const auto* detail : {"--gc-sections", "build.ninja", "ZipFile", "subprocess.run(", "Temporary breakpoint"})
    if (cli.contains(detail)) throw std::runtime_error("Move trial detail out of the Studio CLI");
  for (const auto* name : {"ship-linux", "ship-os", "ship-oz", "ship-lto"})
    if (read("mcpp.toml", 100).contains(name))
      throw std::runtime_error("Keep the experimental profiles in isolated workspaces");

  module("source", "profile_settings(");
  module("compile", "scripts/dev/build.sh", 90);
  module("link", "studio_elf_map.compare(", 130);
  module("runtime", "unwind(", 135);
  module("stack", "set debug-file-directory", 125);
  for (const auto& analysis : {module("inputs", "gcc_links("), module("map", "attribution_sha256"),
                               module("profiles", "profile_settings(", 60), module("matrix", "def sizes("),
                               module("objects", "plugin_input(", 75), module("environment", "def unchanged(", 80),
                               module("bundle", "make_manifest("), module("compare", "repeatable(")})
    if (analysis.contains("subprocess")) throw std::runtime_error("Analysis must not launch child programs");
  read("tests/ci/studio_elf_preset_test.py", 180);
  for (const auto* unit : {"map", "bundle", "runtime", "compare", "stack", "matrix", "timing", "scenarios"})
    read(std::string("tests/ci/studio_elf_") + unit + "_test.py", 155);
}

void check_timing() {
  const auto app = read("examples/studio/main.cpp", 50);
  const auto clock = read("examples/studio/first_frame.cpp", 45);
  if (!read("examples/studio/mcpp.toml", 55).contains("\"first_frame.cpp\"") ||
      !app.contains("report_first_frame();") || app.contains("CLOCK_MONOTONIC") ||
      !clock.contains("CGPUI_STUDIO_FIRST_FRAME") || !clock.contains("CLOCK_MONOTONIC") ||
      read("examples/studio/first_frame.hpp", 15).contains("clock_gettime"))
    throw std::runtime_error("Studio launch clock must stay opt-in and local to the example");
  module("timing", "time.CLOCK_MONOTONIC", 115);
  module("scenarios", "interleave(", 110);
  module("trials", "studio_elf_timing.measure(", 110);
}
} // namespace

int main() try {
  check_experiment();
  check_timing();
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
