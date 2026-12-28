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

std::string read(const std::string& path, int max_lines = 0) {
  std::ifstream stream(root / path);
  std::string text(std::istreambuf_iterator<char>{stream}, {});
  if (text.empty() || (max_lines && std::ranges::count(text, '\n') + !text.ends_with('\n') > max_lines))
    throw std::runtime_error("missing or oversized: " + path);
  return text;
}

void check(const std::string& path, const std::string& text, std::initializer_list<std::string> required,
           std::initializer_list<std::string> forbidden = {}) {
  for (const auto& token : required)
    if (!text.contains(token)) throw std::runtime_error(path + " missing " + token);
  for (const auto& token : forbidden)
    if (text.contains(token)) throw std::runtime_error(path + " depends on " + token);
}

void composition() {
  const auto app = read("examples/studio/mcpp.toml");
  check("workspace", read("mcpp.toml"), {"\"examples/studio\"", "\"tests/studio\""});
  check("studio", app, {"targets.lab_studio]", "targets.cgpui_studio_scene]", "cgpui.dates =",
      "cgpui.media-player =", "cgpui.media-win32 =", "cgpui.media-xaudio ="},
      {"cgpui.devtools", "cgpui.ui-testing", "tests/", "src/", "cgpui.example-maps =", "cgpui.maps-archive",
       "cgpui.media-sndfile", "cgpui.media-pulse-devices", "-lpulse", "-lsndfile"});
  const auto section = [&](const std::string& header) {
    const auto begin = app.find(header);
    if (begin == app.npos) throw std::runtime_error("studio missing " + header);
    return app.substr(begin, app.find("\n[", begin) - begin);
  };
  check("studio defaults", section("[dependencies]"), {"cgpui.media-player ="},
        {"media-win32", "media-xaudio", "media-avi", "media-pulse"});
  check("studio windows", section("[target.'cfg(os = \"windows\")'.dependencies]"),
        {"cgpui.media-win32 =", "cgpui.media-xaudio ="}, {"media-avi", "media-pulse"});
  check("studio linux", section("[target.'cfg(os = \"linux\")'.dependencies]"),
        {"cgpui.media-avi =", "cgpui.media-pulse ="}, {"media-win32", "media-xaudio"});
  for (const std::string family : {"dock", "data_grid", "charts", "markdown", "maps_scene", "pdf", "scene3d"}) {
    auto package = family;
    std::ranges::replace(package, '_', '-');
    check("studio", app, {"cgpui.example-" + package + " ="});
    check(family, read("examples/" + family + "/mcpp.toml"), {}, {"example-studio", "../studio"});
  }
  for (const auto& member : fs::directory_iterator(root / "packages")) {
    if (!fs::is_regular_file(member.path() / "mcpp.toml")) continue;
    const auto name = member.path().filename().string();
    check(name, read("packages/" + name + "/mcpp.toml"), {}, {"example-studio", "examples/studio"});
  }
  check("minimal lab", read("examples/component_lab/mcpp.toml"), {}, {"example-studio", "../studio"});
  check("dock content", read("examples/dock/content.hpp"), {}, {"studio/", "media/", "pdf/", "maps/"});
  for (const std::string unit : {"main", "layout", "panels", "paint", "input", "editors",
                                 "playback", "playback_output"}) {
    const auto file = unit + ".cpp";
    check("studio manifest", app, {"\"" + file + "\""});
    const auto text = read("examples/studio/" + file, 150);
    check(file, text, {}, {"src/", "tests/", "windows.h", "xcb/", "AppKit/", "FPDF_"});
    if (unit != "playback_output")
      check(file, text, {}, {"media/mf.hpp", "media/xaudio.hpp", "media/avi.hpp", "media/pulse.hpp"});
  }
  check("panels", read("examples/studio/panels.hpp", 95), {"dock::Content"}, {" { return ", "src/"});
  check("playback", read("examples/studio/playback.hpp", 70), {"class Playback"},
        {" { return ", "dock/", "media/mf.hpp", "media/xaudio.hpp", "media/avi.hpp", "media/pulse.hpp"});
  check("transport", read("examples/studio/playback.cpp"), {"Player::AudioControls::disabled",
        "session_->pause()", "player_->cancel_refresh(cx)"}, {"pdf/", "maps/", "charts/"});
  check("muted adapter", read("examples/studio/playback_output.cpp"),
        {"open_mf", "open_xaudio", "defined(__linux__)", "open_avi", "open_pulse", "gain(0)", "silent("},
        {"open_sndfile", "open_pulse_device", "pulse_devices(", "<pulse/", "CGPUI_TEST_AUDIO"});
}

void msvc_trials() {
  const std::string folder = "scripts/ci/size_tools/studio_";
  check("msvc entry", read("scripts/ci/studio_msvc.py", 80),
        {"matrix.measure(", "verify_runtime(", "links_sha256", "--runtime"},
        {"build.ninja", "subprocess.run", "subprocess.Popen", "json.load"});
  check("msvc matrix", read(folder + "msvc_matrix.py", 125),
        {"studio_build.release(", "inspect_inputs(", "check_files(", "comparison(", "saving_vs_release"},
        {"subprocess", "ctypes", "unpack_from"});
  check("msvc inputs", read(folder + "msvc_inputs.py", 160),
        {"inspect_inputs(", "/MT", "/O2", "/DNDEBUG", "sha256("}, {"subprocess", "ctypes"});
  check("msvc link", read(folder + "msvc_link.py", 125),
        {"K32GetProcessMemoryInfo", "verify_relink(", "/OPT:NOREF,NOICF", "/OPT:REF,ICF", "/DEBUG:FULL"},
        {"shell=True", "OpenProcess", "build.ninja"});
  check("msvc symbols", read(folder + "msvc_symbols.py", 100),
        {"verify_pdb(", "addresses(", "--relative-address", "source_lines=False"},
        {"shell=True", "ctypes", "build.ninja"});
  check("pdb identity", read(folder + "pdb.py", 135),
        {"verify_pdb(", "RSDS", "MSF 7", "stamp_offsets("}, {"subprocess", "ctypes"});
  check("msvc runtime", read(folder + "msvc_runtime.py", 140),
        {"native.studio_runs(", "native.readback(", "physical_input=False", "software", "luid",
         "from windows_session import session", "session() != desktop", "digest(binary) != expected", "run=checked_run"},
        {"subprocess", "ctypes", "build.ninja"});
  for (const std::string unit : {"msvc_matrix", "msvc_inputs", "msvc_link", "msvc_symbols", "pdb", "msvc_runtime"})
    read("tests/ci/studio_" + unit + "_test.py", 165);
  check("pe fixtures", read(".github/workflows/phase-g-windows-linux.yml"), {"studio_*_test.py"});
}

void coverage() {
  const auto tests = read("tests/studio/mcpp.toml");
  check("studio suite", tests, {"cgpui.example-studio =", "targets.lab_studio_probe]", "native.cpp"},
        {"cgpui.media-pulse-devices"});
  check("stream host", read("examples/studio/layout.cpp"), {"Group::stream", "DockSplit"});
  check("stream probe", tests, {"targets.lab_studio_stream]", "stream_main.cpp", "stream_probe.cpp"});
  check("stream main", read("tests/studio/stream_main.cpp", 75),
        {"FrameObserver", "set_ui_timing(true)", "create_renderer(", "set_compact_uploads("}, {"environment()", "src/"});
  check("stream state", read("tests/studio/stream_probe.hpp", 80), {"class Probe"}, {"src/"});
  check("stream steps", read("tests/studio/stream_probe.cpp", 180),
        {"append_signal(", "same_device(", "device_generation", "present_sequence", "physical=unverified",
         "native_plot_transfer.hpp", "native_plot::submitted(", "payloads="}, {"src/"});
  check("stream report", read("scripts/dev/studio_stream_report.py", 190),
        {"def summarize(", "median_of_process_percentiles", "requested_bytes", "unverified",
         "--compact", "payloads"}, {"subprocess"});
  read("tests/ci/studio_stream_report_fixture_test.py", 190);
  for (const std::string unit : {"groups", "movement", "field_selection", "maximize_focus",
                                 "hidden_focus", "signal_pick", "playback", "journal", "journal_inline",
                                 "journal_table_format", "journal_visible_edit", "journal_visible_break",
                                 "journal_visible_lines", "journal_visible_lines_edit", "switch", "stream",
                                 "stream_rtl_focus"}) {
    const auto name = unit + "_test.cpp";
    check("studio suite", tests, {"\"" + name + "\""});
    check(name, read("tests/studio/" + name, 210), {}, {"src/"});
  }
  for (const std::string file : {"native.cpp", "probe.hpp", "probe_data.hpp", "probe_field.hpp",
                                 "probe_pixels.hpp"})
    check(file, read("tests/studio/" + file, 165), {}, {"src/"});
  check("studio opt-in", read("tests/studio/native.cpp"),
        {"CGPUI_TEST_AUDIO", "files.movie.clear()", "!local(files.movie)", "is_regular_file("});
  check("studio media probe", read("tests/studio/probe_field.hpp"),
        {"!check_movie", "audio-not-authorized", "media::Phase::closed", "media::Phase::paused",
         "media=hidden ticking=0", "played != movie.metrics.played", "phase == \"resumed\""},
        {"#ifdef _WIN32", "open_pulse(", "open_avi("});
  check("pe report", read("scripts/ci/studio_size.py", 160),
        {"size_tools", "lab_studio", "studio_build.build()", "check_imports"}, {"build.ninja", "cxx_link"});
  check("pe build", read("scripts/ci/size_tools/studio_build.py", 90),
        {"scripts/dev/build.ps1", "select_artifacts", "parse_build", "check_graph"});
  check("pe isolation", read("scripts/ci/size_tools/studio_links.py", 120),
        {"expected_libraries", "link_edges", "check_imports"}, {"subprocess"});
  check("pe graph", read("scripts/ci/size_tools/studio_ninja.py", 95),
        {"cxx_link", "unit_ldflags"}, {"subprocess"});
  check("map relink", read("scripts/ci/size_tools/studio_maps.py", 105),
        {"checked_edges", "verify_relink", "summarize", "TemporaryDirectory",
         "check_symbol=check_default_symbol", "compact_upload.obj", "subtitles_srt.obj"}, {"shell=True"});
  check("pe stamps", read("scripts/ci/size_tools/studio_pe.py", 100), {"verify_relink"}, {"subprocess"});
  check("map symbols", read("scripts/ci/size_tools/studio_symbols.py", 115),
        {"ambiguous_object_rows", "distinct_function_addresses"}, {"subprocess"});
  check("svg archive trial", read("scripts/ci/size_tools/studio_svg.py", 130),
        {"svg_lunasvg_rasterization_test", "verify_relink", "TemporaryDirectory"}, {"shell=True"});
  for (const std::string unit : {"maps", "pe", "symbols", "svg"})
    read("tests/ci/studio_" + unit + "_test.py", 140);
  read("tests/ci/studio_size_test.py", 170);
  read("tests/ci/studio_links_test.py", 160);
  check("output isolation", read("tests/ci/studio_output_map_test.py", 60),
        {"watch_xaudio_devices", "OutputMonitor", "OutputPicker", "lab_empty", "lab_studio"});
  check("markdown drafts", read("src/markdown/workspace_focus.cpp"), {"Workspace::take_cancelled_preedit"});
}
} // namespace

int main() try {
  composition();
  coverage();
  msvc_trials();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
