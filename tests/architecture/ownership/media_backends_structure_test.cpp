#include "r3_structure.hpp"
#include "media_allocation_checks.hpp"
#include "media_device_checks.hpp"

namespace {
using namespace r3_structure;
using Tokens = std::initializer_list<std::string>;
const Tokens owners{"avi", "sndfile", "pulse"};
const Tokens adapters{"media-avi", "media-sndfile", "media-pulse", "-lsndfile", "-lpulse"};
const std::string linux_table = "[target.'cfg(os = \"linux\")'.";

void table(const std::string& path, const std::string& header, Tokens required, Tokens excluded = {}) {
  auto manifest = read(path);
  std::erase(manifest, '\r');
  const auto start = manifest.find("\n" + header + "\n");
  if (start == manifest.npos) throw std::runtime_error(path + " missing " + header);
  const auto text = manifest.substr(start + 1, manifest.find("\n[", start + 1) - start - 1);
  for (const auto& token : required)
    if (!text.contains(token)) throw std::runtime_error(path + header + " missing " + token);
  for (const auto& token : excluded)
    if (text.contains(token)) throw std::runtime_error(path + header + " must not depend on " + token);
}

void manifests() {
  for (const std::string package : {"media", "media-player", "media-win32", "media-xaudio", "app", "ui"})
    check("packages/" + package + "/mcpp.toml", {}, adapters);
  for (const auto& name : owners) {
    const auto package = "packages/media-" + name;
    const auto path = package + "/mcpp.toml";
    const auto sources = "../../src/media/" + name + "/*.cpp";
    check("mcpp.toml", {"\"" + package + "\""});
    check(path, {"[targets.cgpui_media_" + name + "]", "cgpui.media ="},
          {"cgpui.media-", "cgpui.app", "cgpui.ui", "cgpui.renderer", "src/media/**", "src/media/*.cpp",
           "media/win32/", "media/xaudio/", "media/player/", "-lpulse", "-lsndfile"});
    for (const auto& other : owners)
      if (other != name) check(path, {}, {"src/media/" + other + "/"});
    if (name == "avi") {
      table(path, "[build]", {sources});
      check(path, {}, {"ldflags", "empty_library.cpp"});
    } else {
      table(path, "[build]", {"sources = []"}, {sources, "-ldl"});
      table(path, linux_table + "build]", {sources, "-ldl"});
      table(path, "[target.'cfg(not(os = \"linux\"))'.build]", {"empty_library.cpp"}, {sources, "-ldl"});
    }
  }
  const std::string devices = "packages/media-pulse-devices/mcpp.toml";
  table("packages/media-pulse/mcpp.toml", linux_table + "build]",
        {"\"!../../src/media/pulse/pulse_devices.cpp\"", "\"!../../src/media/pulse/pulse_watch.cpp\""});
  const Tokens optional{"pulse_devices.cpp", "pulse_watch.cpp", "-ldl"};
  table(devices, "[build]", {"sources = []"}, optional);
  table(devices, linux_table + "build]", {"\"../../src/media/pulse/pulse_devices.cpp\"",
                                         "\"../../src/media/pulse/pulse_watch.cpp\""}, {"\"!../../"});
  table(devices, "[target.'cfg(not(os = \"linux\"))'.build]", {"empty_library.cpp"}, optional);
  for (const std::string path : {"tests/media_player/mcpp.toml", "examples/media/mcpp.toml"}) {
    table(path, "[dependencies]", {}, adapters);
    table(path, "[target.'cfg(os = \"windows\")'.dependencies]", {}, adapters);
    table(path, linux_table + "dependencies]", {"cgpui.media-avi =", "cgpui.media-sndfile =",
          "cgpui.media-pulse =", "cgpui.media-pulse-devices ="}, {"media-win32", "media-xaudio"});
  }
  table("tests/media/mcpp.toml", "[dependencies]", {"cgpui.media-avi ="}, {"media-sndfile", "media-pulse"});
  table("tests/media/mcpp.toml", linux_table + "dependencies]", {"cgpui.media-sndfile ="}, {"media-pulse"});
  table("tests/media_player/mcpp.toml", "[targets.lab_media_allocations]",
        {"kind = \"bin\"", "main = \"allocation_probe.cpp\""});
  table("tests/media_player/mcpp.toml", "[test]", {"output_cycles_test.cpp"}, {"allocation_probe.cpp"});
  check("examples/media/main.cpp", {"open_avi", "open_sndfile", "open_pulse"}, {"src/media/"});
  check("examples/media/scene.cpp", {}, {"open_avi", "open_sndfile", "open_pulse"});
}

void leaves() {
  for (const auto& name : owners) {
    const auto leaf = "cgpui/media/" + name + ".hpp";
    const auto path = "include/" + leaf;
    const auto target = "media_" + name + "_header_cleanliness";
    const auto test = "tests/header_cleanliness/" + target + ".cpp";
    read(path, 30);
    check(path, {name == "pulse" ? "media/output.hpp" : "media/decoder.hpp", "open_" + name + "("},
          {"<sndfile.h>", "<pulse/", "<dlfcn.h>", "internal.hpp", "src/", "return ", "class Reader",
           "media/session.hpp", "media/player.hpp", "cgpui/ui/", "cgpui/renderer/"});
    read(test, 5);
    check(test, {"#include \"" + leaf + "\""});
    table("tests/header_cleanliness/mcpp.toml", "[test]", {"\"" + target + ".cpp\""});
    check("scripts/ci/architecture-header-targets.txt", {target + "|" + test});
  }
}

void ownership() {
  std::string pulse;
  for (const std::string dir : {"src/media", "include/cgpui/media"}) {
    for (const auto& file : fs::recursive_directory_iterator(root / dir)) {
      const auto ext = file.path().extension();
      if (ext != ".hpp" && ext != ".cpp") continue;
      const auto path = file.path().lexically_relative(root).generic_string();
      const auto owner = file.path().parent_path().filename().string();
      for (const auto& name : owners) {
        if (owner == name) continue;
        check(path, {}, {"media/" + name + ".hpp", "../" + name + "/"});
        if (dir == "src/media") check(path, {}, {"open_" + name + "("});
      }
      if (owner != "sndfile") check(path, {}, {"<sndfile.h>", "sf_open_fd", "sf_readf_short"});
      if (owner != "pulse") check(path, {}, {"<pulse/", "pa_mainloop_", "pa_stream_"});
      if (std::ranges::find(owners, owner) == owners.end()) continue;
      const auto text = read(path, ext == ".cpp" ? 165 : 90);
      check(path, {}, {"examples/", "tests/", "cgpui/ui/", "cgpui/renderer/", "cgpui/prelude", "windows.h",
                       "media/mf.hpp", "media/xaudio.hpp", "media/player.hpp", "media/session.hpp",
                       "session_internal.hpp", "stream_internal.hpp", "player_internal.hpp"});
      if (owner == "avi") check(path, {}, {"dlopen", "<dlfcn.h>"});
      if (owner == "pulse" && file.path().filename() != "pulse_devices.cpp")
        check(path, {}, {"open_pulse_device(", " pulse_devices()", "context_get_sink_info_list"});
      if (owner == "pulse" && file.path().filename() != "pulse_watch.cpp")
        check(path, {}, {"watch_pulse_devices", "pa_context_subscribe", "pa_context_set_subscribe_callback"});
      if (owner == "pulse" && ext == ".cpp") pulse += text;
    }
  }
  for (const auto* method : {"Output::status(", "Output::submit(", "Output::running(", "Output::gain("})
    if (!pulse.contains(method)) throw std::runtime_error(std::string("missing pulse implementation: ") + method);
  check("src/media/avi/riff.cpp", {"File::open(", "File::next(", "local_->read("}, {"fstream", "seekg("});
  check("src/media/avi/local_file.cpp", {"open_avi(", "Reader::open(", "File::open(", "is_regular_file",
        "std::filesystem::canonical(", "std::filebuf", "pubseekoff(", "sgetn(", "std::ios_base::failure"},
        {"open_indexed(", "std::ifstream"});
  check("tests/media/avi_format_test.cpp", {"local_sources(", "invalid.push_back(", "first->reset()",
        "distant_frames(tmp)", "frame.rgba[6]"});
  check("src/media/avi/headers.cpp", {"Result<Description> describe("});
  check("src/media/avi/index.cpp", {"Result<Index> index_movie("});
  check("src/media/avi/open.cpp", {"open_indexed(", "Reader::open("}, {"Reader::next(", "open_avi(", "fstream"});
  check("src/media/avi/decode.cpp", {"Reader::next(", "Reader::seek(", "Reader::video(", "Reader::audio("});
  check("src/media/sndfile/sndfile_internal.hpp", {"__has_include(<sndfile.h>)", "class Reader"});
  check("src/media/sndfile/sndfile_open.cpp", {"open_sndfile(", "dlopen(\"libsndfile.so.1\"", "sf_open_fd",
                                              "Error::unavailable"}, {"Reader::next("});
  check("src/media/sndfile/sndfile_read.cpp", {"Reader::next(", "Reader::seek(", "Reader::read("}, {"dlopen"});
  check("src/media/pulse/pulse_api_internal.hpp", {"__has_include(<pulse/pulseaudio.h>)"});
  check("src/media/pulse/pulse_api.cpp", {"dlopen(\"libpulse.so.0\"", "pa_stream_write"}, {"Output::"});
  check("src/media/pulse/pulse_output.cpp", {"open_pulse(", "Output::open(", "Error::unavailable",
        "stream_set_underflow_callback", "output_starvations"}, {"dlopen"});
  check("src/media/avi/index.cpp", {"video_start = video_time("});
  check("examples/media/main.cpp", {"seek(p.format.video_start)"});
}

void suite(const std::string& dir, Tokens tests) {
  for (const auto& test : tests) {
    table(dir + "mcpp.toml", "[test]", {"discover", "\"" + test + "\""});
    check(dir + test, {"int main("}, {"src/media/", "internal.hpp"});
  }
}

void recovery() {
  check("include/cgpui/media/session.hpp", {"bool output_lost", "bool reopen_output();", "bool needs_poll() const;"});
  check("src/media/session.cpp", {"gain_pending"});
  check("src/media/presentation.cpp", {"Playback::needs_poll()", "MediaSession::presentation_changed(",
        "gain_pending", "rate_pending", "play_pending"}, {"status()", "schedule_timer", "request_render"});
  check("src/media/player/refresh.cpp", {"schedule_timer", "cancel_timer", "weak_ptr", "presentation_changed(",
        "needs_poll()", "request_render()"}, {"session.status()"});
  for (const auto* path : {"examples/media/scene.cpp", "examples/studio/playback.cpp"})
    check(path, {"update_refresh(cx)"}, {".gain_pending", ".rate_pending", "schedule_timer("});
  check("src/media/session_output.cpp", {"MediaSession::reopen_output(", "Stream::connect_output(",
        "Stream::output_failure(", "Stream::discard_buffers("}, {"open_mf", "open_avi", "open_pulse", "open_xaudio"});
  check("src/media/session_worker.cpp", {"visible.output_lost", "discard_buffers()"}, {"open_pulse", "open_xaudio"});
  check("src/media/player/input.cpp", {"reopen_output()"}, {"connect_output(", "open_pulse", "open_xaudio"});
  check("src/media/player/player.cpp", {"Retry audio output", "Audio output lost"});
  check("src/media/player/semantics.cpp", {"primary_label(true)"});
  check("src/media/player/paint.cpp", {"primary_label(false)"});
  check("tests/media_player/output_reopen_test.cpp", {"open_mf", "open_avi", "open_pulse", "open_xaudio",
        "CGPUI_TEST_AUDIO", "reopen_output()"});
  check("tests/media_player/native.cpp", {"probe_launch.hpp", "probe_output.hpp", "probe_window.hpp"});
  check("tests/media_player/probe_launch.hpp", {"open_pulse", "open_avi", "open_xaudio", "open_mf"});
  check("tests/media_player/probe_output.hpp", {"OutputCycle", "same_window", "dispatch_keystroke"});
  check("tests/media_player/long_session.cpp", {"open_pulse", "open_avi", "timecode(", "frame_released="});
  check("src/media/stream_audio.cpp", {"Stream::fill_audio_gap(", "next_audio_pts("});
  check("src/media/stream_fill.cpp", {"video_finished()", "fill_audio_gap()"});
}
} // namespace

int main() try {
  manifests();
  leaves();
  ownership();
  recovery();
  allocation_boundary();
  allocation_leaves();
  device_boundaries();
  suite("tests/media/", {"avi_test.cpp", "avi_format_test.cpp", "sndfile_test.cpp", "session_output_test.cpp",
                         "session_tail_test.cpp", "session_select_output_test.cpp"});
  suite("tests/media_player/", {"pulse_test.cpp", "pulse_session_test.cpp", "output_reopen_test.cpp",
                                "player_output_test.cpp", "pulse_offline_test.cpp", "paused_gain_test.cpp",
                                "audio_caption_poll_test.cpp", "output_device_test.cpp", "output_picker_test.cpp",
                                "output_watch_test.cpp", "output_refresh_test.cpp"});
  check("tests/media/sndfile_test.cpp", {"open_sndfile", "sync.wav", "sync.flac"});
  check("tests/media_player/pulse_session_test.cpp", {"CGPUI_TEST_AUDIO", "open_pulse", "open_sndfile", "open_avi"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
