#include "scene_structure.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& file) {
  std::ifstream stream(std::filesystem::path{CGPUI_SOURCE_ROOT} / file);
  if (!stream) throw std::runtime_error("Missing: " + file);
  return {std::istreambuf_iterator<char>(stream), {}};
}
} // namespace

int main() {
  try {
    const std::string lab = "examples/component_lab/";
    if (!read("mcpp.toml").contains("\"examples/component_lab\"")) return 1;
    const auto manifest = read(lab + "mcpp.toml");
    for (const auto* target : {"lab_empty", "lab_button", "component_lab", "lab_progress_probe"}) {
      if (!manifest.contains("[targets." + std::string(target) + "]")) return 2;
    }
    if (!manifest.contains("\"tests/progress_test.cpp\"") ||
        !manifest.contains("\"tests/button_scene_test.cpp\"") ||
        !manifest.contains("\"progress.cpp\"") || !manifest.contains("\"progress_paint.cpp\"")) return 3;
    const auto probe = manifest.find("[targets.lab_progress_probe]");
    if (manifest.substr(0, probe).contains("probe.cpp") ||
        !manifest.substr(probe).contains("main = \"probe.cpp\"")) return 8;
    for (const auto* file : {"empty.cpp", "button.cpp", "main.cpp", "window.cpp", "window.hpp",
                             "button_scene.cpp", "button_scene.hpp",
                             "progress.hpp", "progress.cpp", "progress_paint.cpp",
                             "progress_layout.cpp", "progress_input.cpp", "progress_number.cpp"}) {
      const auto src = read(lab + file);
      if (src.contains("src/ui/") || src.contains("src/renderer/") ||
          src.contains("operator new(") || src.contains("probe.hpp")) return 4;
    }
    if (!read(lab + "progress_layout.cpp").contains("Progress::arrange(") ||
        !read(lab + "progress_number.cpp").contains("struct NumberEdit") ||
        !read(lab + "progress_input.cpp").contains("Progress::handle_event(") ||
        read(lab + "progress.hpp").contains("NumberEdit") ||
        read(lab + "progress.cpp").contains("ImeComposition")) return 9;
    for (const auto* file : {"empty.cpp", "button.cpp", "button_scene.cpp", "window.cpp"}) {
      if (read(lab + file).contains("progress.hpp")) return 5;
    }
    for (const auto* package : {"app", "ui", "renderer", "core"}) {
      if (read("packages/" + std::string(package) + "/mcpp.toml").contains("component_lab")) return 6;
    }
    using scene_guard::check;
    check("scripts/ci/size_tools/progress.py", {"defread_trace(", "defparse_trace("},
          {"subprocess", "progress_pairs"}, 55);
    check("scripts/ci/size_tools/progress_pairs.py", {"deflaunches(", "read_trace(text,backend,WARMUP,SAMPLES)",
          "commands!=10", "draws!=10", "i>=2andupload", "adapter_luid", "_paired(", "mad=median("},
          {"subprocess", "read_bytes(", "write_bytes(", "vulkan_damage_host"}, 150);
    check("scripts/dev/progress_version_evidence.py", {"files.release_commands(", "files.completed_log(",
          "check_diagnostics(", "samples.parse(", "samples.summarize(", "check_builds(", "report.json"},
          {"subprocess", "host.sample(", "exclusive("}, 80);
    check("scripts/dev/measure_progress_versions.py", {"withexclusive():", "evidence.verify(",
          "evidence.check_builds(", "exist_ok=False", "files.check_saved(", "timeout=240", "--verify"},
          {"shell=True", "host.admit("}, 105);
    check("tests/ci/progress_pairs_fixture_test.py", {"pairs.launches(", "pairs.parse(", "pairs.summarize("},
          {"subprocess"}, 150);
    check("tests/ci/progress_versions_fixture_test.py", {"test_lease_order_and_offline_replay",
          "test_invalid_inputs_do_not_launch", "self.measure(verify=True)"}, {"subprocess.run("}, 155);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 7;
  }
  return 0;
}
