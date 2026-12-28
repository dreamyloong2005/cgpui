#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
namespace fs = std::filesystem;
const fs::path root{CGPUI_SOURCE_ROOT};

std::string read(const std::string& path, int limit = 0) {
  std::ifstream file(root / path);
  std::string text(std::istreambuf_iterator<char>{file}, {});
  if (text.empty() || (limit && std::ranges::count(text, '\n') + !text.ends_with('\n') > limit))
    throw std::runtime_error("missing or oversized: " + path);
  return text;
}

void neutral(const std::string& path, int lines) {
  const auto text = read(path, lines);
  for (auto token : {"windows.h", "mfapi.h", "mfreadwrite", "cgpui/ui/", "renderer/",
                     "internal.hpp", "examples/"})
    if (text.contains(token)) throw std::runtime_error(path + " depends on " + token);
}

void offline_ci() {
  const auto workflow = read(".github/workflows/phase-g-windows-linux.yml");
  const auto begin = workflow.find("  linux-examples-smoke:");
  if (begin == workflow.npos) throw std::runtime_error("missing Linux smoke job");
  const auto job = workflow.substr(begin, workflow.find("  windows-architecture-header:", begin) - begin);
  for (auto token : {"libsndfile1-dev", "libpulse-dev", "flac", "scripts/ci/media_offline.py",
                     "pulseaudio-utils", "scripts/ci/media_routing.py"})
    if (!job.contains(token)) throw std::runtime_error(std::string("Linux media CI missing ") + token);
  const auto driver = read("scripts/ci/media_offline.py", 90);
  for (auto token : {"scripts/dev/media_fixture.py", "scripts/dev/test.sh", "tests/media_player",
                     "pulse_offline", "verify(decode, offline)", "unix:/dev/null/"})
    if (!driver.contains(token)) throw std::runtime_error(std::string("offline driver missing ") + token);
  read("tests/ci/media_offline_fixture_test.py", 100);
  read("tests/ci/media_routing_fixture_test.py", 100);
  const auto server = read("scripts/ci/media_private_pulse.py", 90);
  const auto route = read("scripts/ci/media_routing.py", 100);
  if (!server.contains("module-null-sink") || !server.contains("'--server', address") ||
      !server.contains("TemporaryDirectory") || !route.contains("select_artifacts(") ||
      !route.contains("sink-inputs") || !route.contains("unload-module"))
    throw std::runtime_error("missing private routing verification");
  const auto probe = read("tests/media_player/virtual_route.cpp", 165);
  if (!probe.contains("CGPUI_TEST_PRIVATE_PULSE") || !probe.contains("select_output(") ||
      probe.contains("pactl") || !read("tests/media_player/mcpp.toml").contains("main = \"virtual_route.cpp\""))
    throw std::runtime_error("virtual output probe must not control the server");
  const auto captions = read("tests/media_player/native_captions.cpp", 165);
  const auto opt_in = captions.find("std::getenv(\"CGPUI_TEST_AUDIO\")");
  const auto missing = captions.find("if (!root || !*root)", opt_in);
  const auto active = captions.find("avi = true;", opt_in);
  if (active == captions.npos || missing > active || captions.find("return 2;", missing) > active ||
      captions.find("output = media::open_pulse;", active) == captions.npos ||
      captions.find("output = media::open_coreaudio;", active) == captions.npos)
    throw std::runtime_error("authorized AVI captions must not fall back to a still without a fixture");
}
} // namespace

int main() try {
  const auto workspace = read("mcpp.toml");
  for (auto item : {"packages/media\"", "packages/media-win32", "tests/media"})
    if (!workspace.contains(item)) return 1;
  for (const std::string package : {"core", "platform", "ui", "renderer", "app", "resources", "raster"})
    if (read("packages/" + package + "/mcpp.toml").contains("cgpui.media")) return 2;
  if (read("include/cgpui/prelude.hpp").contains("media/") ||
      read("examples/component_lab/mcpp.toml").contains("cgpui.media")) return 3;

  const auto base = read("packages/media/mcpp.toml");
  if (!base.contains("../../src/media/*.cpp") || base.contains("win32") ||
      base.contains("mfplat") || base.contains("cgpui.ui")) return 4;
  const auto windows = read("packages/media-win32/mcpp.toml");
  if (!windows.contains("../../src/media/win32/*.cpp") || !windows.contains("mfreadwrite.lib") ||
      !windows.contains("cfg(os = \"windows\")") || !windows.contains("cgpui.media =")) return 5;
  const auto manifest = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string leaf : {"decoder", "mf", "waveform"}) {
    const auto path = "cgpui/media/" + leaf + ".hpp";
    neutral("include/" + path, 90);
    const auto name = "media_" + leaf + "_header_cleanliness.cpp";
    if (!manifest.contains(name) || !ci.contains(name) ||
        !read("tests/header_cleanliness/" + name, 5).contains(path)) return 6;
  }
  neutral("src/media/waveform.cpp", 165);
  bool provider = false;
  for (const auto& item : fs::directory_iterator(root / "src/media/win32")) {
    const auto name = item.path().filename().string();
    if (!name.ends_with(".cpp") && !name.ends_with(".hpp")) continue;
    const auto text = read("src/media/win32/" + name, name.ends_with(".cpp") ? 165 : 90);
    if (text.contains("cgpui/ui/") || text.contains("examples/") || text.contains("renderer/")) return 7;
    if (name.ends_with(".cpp") && text.contains("open_mf(")) provider = true;
  }
  if (!provider) return 8;
  const auto suite = read("tests/media/mcpp.toml");
  for (const std::string test : {"waveform_test.cpp", "mf_test.cpp"}) {
    if (!suite.contains(test)) return 9;
    read("tests/media/" + test);
  }
  read("scripts/dev/media_fixture.py", 165);
  read("tests/ci/media_fixture_test.py", 165);
  for (const std::string part : {"avi", "content", "timecode"})
    read("scripts/dev/media_tools/" + part + ".py", 165);
  read("tests/ci/media_long_fixture_test.py", 165);
  offline_ci();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 10;
}
