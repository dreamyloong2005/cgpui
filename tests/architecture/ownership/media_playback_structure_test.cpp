#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
namespace fs = std::filesystem;
const fs::path root{CGPUI_SOURCE_ROOT};
using Tokens = std::initializer_list<std::string>;

std::string read(const std::string& path, int limit = 0) {
  std::ifstream file(root / path);
  std::string text(std::istreambuf_iterator<char>{file}, {});
  if (text.empty() || (limit && std::ranges::count(text, '\n') + !text.ends_with('\n') > limit))
    throw std::runtime_error("missing or oversized: " + path);
  return text;
}

void check(const std::string& path, const std::string& text, Tokens must, Tokens forbidden = {}) {
  for (const auto& word : must)
    if (!text.contains(word)) throw std::runtime_error(path + " missing " + word);
  for (const auto& word : forbidden)
    if (text.contains(word)) throw std::runtime_error(path + " depends on " + word);
}

std::string section(const std::string& manifest, const std::string& header) {
  const auto begin = manifest.find(header);
  if (begin == manifest.npos) throw std::runtime_error("missing manifest table: " + header);
  return manifest.substr(begin, manifest.find("\n[", begin) - begin);
}

void packages() {
  check("workspace", read("mcpp.toml"),
        {"\"packages/media-player\"", "\"packages/media-xaudio\"", "\"examples/media\"", "\"tests/media_player\""});
  const Tokens backends{"media-win32", "media-xaudio", "mfreadwrite.lib", "xaudio2.lib"};
  const auto base = read("packages/media/mcpp.toml");
  check("media", base, {"../../src/media/*.cpp"}, backends);
  check("media", base, {}, {"cgpui.ui", "cgpui.renderer", "media-player", "src/media/**"});
  check("media-player", read("packages/media-player/mcpp.toml"),
        {"cgpui.media =", "cgpui.ui =", "../../src/media/player/*.cpp"}, backends);
  check("media-win32", read("packages/media-win32/mcpp.toml"), {},
        {"media-xaudio", "xaudio2.lib", "media-player"});
  const auto output = read("packages/media-xaudio/mcpp.toml");
  check("media-xaudio", output, {"cgpui.media ="}, {"media-win32", "mfplat.lib", "cgpui.ui", "media-player"});
  const std::string windows = "[target.'cfg(os = \"windows\")'.";
  check("xaudio platform", section(output, windows + "build]"),
        {"../../src/media/xaudio/*.cpp", "xaudio2.lib", "ole32.lib"});
  check("xaudio defaults", section(output, "[build]"), {}, {"src/media/xaudio/", "xaudio2.lib"});
  for (const std::string path : {"examples/media/mcpp.toml", "tests/media_player/mcpp.toml"}) {
    const auto app = read(path);
    check(path, section(app, "[dependencies]"), {"cgpui.media-player ="}, backends);
    check(path, section(app, windows + "dependencies]"), {"cgpui.media-xaudio =", "cgpui.media-win32 ="});
  }
}

void leaves() {
  const auto headers = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string name : {"output", "session", "xaudio", "player", "subtitles"}) {
    const auto path = "cgpui/media/" + name + ".hpp";
    const auto leaf = read("include/" + path, 90);
    check(path, leaf, {}, {"internal.hpp", "src/", " { return ", "windows.h", "xaudio2.h", "mfapi.h",
                           "media/xaudio.hpp", "media/mf.hpp", "examples/", "std::jthread", "std::mutex"});
    if (name != "player") check(path, leaf, {}, {"cgpui/ui/", "cgpui/renderer/", "media/player.hpp"});
    if (name == "output" || name == "xaudio") check(path, leaf, {}, {"media/session.hpp"});
    const auto test = "media_" + name + "_header_cleanliness.cpp";
    check("header suite", headers, {"\"" + test + "\""});
    check("header matrix", ci, {"|tests/header_cleanliness/" + test});
    check(test, read("tests/header_cleanliness/" + test, 5), {"#include \"" + path + "\""});
  }
}

void implementations() {
  for (const std::string owner : {"", "win32/", "xaudio/", "player/"}) {
    const auto directory = "src/media/" + owner;
    for (const auto& entry : fs::directory_iterator(root / directory)) {
      const auto name = entry.path().filename().string();
      if (!name.ends_with(".cpp") && !name.ends_with(".hpp")) continue;
      const auto path = directory + name;
      const auto text = read(path, name.ends_with(".cpp") ? 165 : 90);
      check(path, text, {}, {"examples/", "cgpui/prelude", "tests/"});
      if (owner != "player/")
        check(path, text, {}, {"cgpui/ui/", "cgpui/renderer/", "media/player.hpp", "player_internal.hpp"});
      if (owner != "xaudio/")
        check(path, text, {}, {"xaudio2.h", "media/xaudio.hpp", "open_xaudio(", "IXAudio2"});
      if (owner != "win32/")
        check(path, text, {}, {"mfapi.h", "mfreadwrite.h", "media/mf.hpp", "open_mf(", "IMFSourceReader"});
      if (owner.empty() || owner == "player/") check(path, text, {}, {"windows.h", "wrl/client.h"});
      if (!owner.empty()) check(path, text, {}, {"session_internal.hpp", "stream_internal.hpp"});
    }
  }
  check("session", read("src/media/session_internal.hpp"), {"OpenDecoder", "OpenOutput"});
  check("worker", read("src/media/session_worker.cpp"), {"MediaSession::State::run"});
  check("stream", read("src/media/stream_internal.hpp"), {"Decoder", "AudioOutput"});
  check("view", read("src/media/player/player_internal.hpp"), {"MediaSession", "Playback"});
  check("xaudio", read("src/media/xaudio/output.cpp"), {"open_xaudio("});
  check("app wiring", read("examples/media/main.cpp", 165), {"open_mf", "open_xaudio"}, {"src/media/"});
  check("scene", read("examples/media/scene.cpp", 165), {}, {"src/media/", "open_mf", "open_xaudio"});
}

void rates_and_subtitles() {
  check("output default", read("src/media/output.cpp"), {"AudioOutput::rate", "AudioOutput::supports_rate"});
  check("media clock", read("src/media/stream_clock.cpp"), {"applied_rate", "buffers.played"});
  check("worker", read("src/media/session_worker.cpp"), {"set_rate(job.rate)"}, {"SetFrequencyRatio"});
  check("xaudio clock", read("src/media/xaudio/output.cpp"), {"SetFrequencyRatio"});
  check("SRT", read("src/media/subtitles_srt.cpp"), {"Subtitles::parse_srt"}, {"ifstream", "Subtitles::at("});
  check("query", read("src/media/subtitles.cpp"), {"Subtitles::at(", "upper_bound"}, {"parse_srt", "ifstream"});
  check("overlay", read("src/media/player/captions.cpp"), {"Player::subtitle()", "Player::State::draw_subtitle"},
        {"parse_srt", "ifstream", "upload_image"});
  check("local file", read("examples/media/subtitle_file.cpp", 70), {"is_regular_file", "Subtitles::max_bytes"});
  check("player", read("include/cgpui/media/player.hpp"), {"class Subtitles;"}, {"subtitles.hpp"});
  check("captions", section(read("tests/media_player/mcpp.toml"), "[targets.lab_media_captions]"),
        {"kind = \"bin\"", "main = \"native_captions.cpp\""});
  check("pixels", read("tests/media_player/native_captions.cpp", 165), {"request_capture", "caption_pixels"});
  check("fullscreen", read("examples/media/fullscreen.cpp", 65), {"cx.defer(", "request_display_state"});
  check("embedded", read("src/media/player/player.cpp"), {"Player::set_immersive"}, {"request_display_state"});
}

void suite(const std::string& name, Tokens tests) {
  const auto dir = "tests/" + name + "/";
  const auto table = section(read(dir + "mcpp.toml"), "[test]");
  check(dir, table, {"discover"});
  for (const auto& test : tests) {
    check(dir, table, {"\"" + test + "\""});
    check(test, read(dir + test), {}, {"src/media/"});
  }
}
} // namespace

int main() try {
  packages();
  leaves();
  implementations();
  rates_and_subtitles();
  suite("media", {"session_test.cpp", "session_race_test.cpp", "session_intent_test.cpp",
                  "session_rate_test.cpp", "session_rate_pending_test.cpp", "subtitles_test.cpp"});
  suite("media_player", {"xaudio_test.cpp", "output_session_test.cpp", "player_test.cpp", "output_cycles_test.cpp",
                         "output_rate_test.cpp", "player_captions_test.cpp", "immersive_test.cpp"});
  check("lab_media", section(read("examples/media/mcpp.toml"), "[targets.lab_media]"),
        {"kind = \"bin\"", "main = \"main.cpp\""});
  check("lab_media_probe", section(read("tests/media_player/mcpp.toml"), "[targets.lab_media_probe]"),
        {"kind = \"bin\"", "main = \"native.cpp\""});
  check("native probe", read("tests/media_player/native.cpp"), {}, {"src/media/"});
  check("lab_media_long", section(read("tests/media_player/mcpp.toml"), "[targets.lab_media_long]"),
        {"kind = \"bin\"", "main = \"long_session.cpp\""});
  check("continuous playback", read("tests/media_player/long_session.cpp", 160),
        {"long_metrics.hpp", "CGPUI_TEST_AUDIO", "open_mf", "open_xaudio"}, {"src/media/"});
  check("long metrics", read("tests/media_player/long_metrics.hpp", 110),
        {"timecode", "GetProcessMemoryInfo", "pacing.take()", "max_cursor_gap_us"}, {"src/media/"});
  check("poll pacing", read("tests/media_player/long_pacing.hpp", 110),
        {"class MeasuredOutput", "device_->status()", "pacing_.record(", "max_cursor_gap"},
        {"src/media/", "sleep_for", "std::cout", "pa_stream_"});
  suite("media_player", {"long_pacing_test.cpp"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
