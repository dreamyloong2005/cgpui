#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "cgpui/media/session.hpp"
#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#elif defined(__APPLE__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/coreaudio.hpp"
#include "cgpui/media/coreaudio_devices.hpp"
#else
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#endif

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

Time played(const Playback& p) {
  return Time(p.metrics.played * 1'000'000 / 48'000);
}

#ifdef _WIN32
constexpr auto backend = "MF/XAudio2";
constexpr auto decode = open_mf;
constexpr auto output = open_xaudio;
constexpr auto list_devices = xaudio_devices;
constexpr auto pinned_output = open_xaudio_device;
#elif defined(__APPLE__)
constexpr auto backend = "AVI/CoreAudio";
constexpr auto decode = open_avi;
constexpr auto output = open_coreaudio;
constexpr auto list_devices = coreaudio_devices;
constexpr auto pinned_output = open_coreaudio_device;
#else
constexpr auto backend = "AVI/PulseAudio";
constexpr auto decode = open_avi;
constexpr auto output = open_pulse;
constexpr auto list_devices = pulse_devices;
constexpr auto pinned_output = open_pulse_device;
#endif

bool exercise(const std::filesystem::path& directory, std::string id = {}) {
  // Count real factory calls: a seek on the old device is not a reopen.
  std::atomic<unsigned> decoders{}, devices{}, pinned{};
  const auto normal = [&](Format format) { ++devices; return output(format); };
  const auto selected = [&](Format format) { ++devices; ++pinned; return pinned_output(format, id); };
  MediaSession session(
      [&](const auto& path, auto stop) { ++decoders; return decode(path, stop); },
      normal);
  session.set_muted(true);
  session.set_volume(0);
  session.open(directory / "sync.avi", true);
  auto p = session.status();
  const auto source = p.source;
  auto generation = p.generation;
  const auto fail = [&](int line, const char* check) {
    std::cerr << backend << ':' << line << ": " << check << " phase=" << int(p.phase)
              << " generation=" << p.generation << " devices=" << devices.load()
              << " position_us=" << p.position.count() << " pts_us=" << (p.frame ? p.frame->pts.count() : -1)
              << " played=" << p.metrics.played << " submitted=" << p.metrics.submitted
              << " error=" << (p.error ? int(*p.error) : -1) << '\n';
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)
  const auto sample = [&](bool play) {
    p = session.status();
    return !p.error && !p.output_lost && p.source == source && p.generation == generation &&
           p.muted && p.volume == 0 && p.rate == 1 && p.metrics.played <= p.metrics.submitted &&
           p.wants_play == (play && p.phase != Phase::ended);
  };
  const auto wait = [&](Phase phase, Time progress = {}) {
    const auto deadline = Clock::now() + (phase == Phase::ended ? 15s : 5s);
    do {
      if (!sample(phase != Phase::paused)) return false;
      if (p.phase == phase && p.frame && p.metrics.submitted && played(p) >= progress) return true;
      std::this_thread::sleep_for(2ms);
    } while (Clock::now() < deadline);
    return false;
  };
  CHECK(source && wait(Phase::playing, 250ms) && decoders == 1 && devices == 1);
  CHECK(p.format.duration == 6s && p.format.sample_rate == 48'000 && p.format.channels == 2);
  CHECK(p.format.width == 320 && p.format.height == 180 && p.position == played(p));

  // The worker may publish another tick between status() and the command,
  // or consume PCM on the new endpoint before we see the acknowledgement.
  const auto before = p;
  const auto start = Clock::now();
  CHECK(id.empty() ? session.reopen_output() : session.select_output(selected));
  ++generation;
  CHECK(sample(true));
  const auto moving = p.position - played(p);
  CHECK(moving >= before.position && moving - before.position <= Clock::now() - start + 100ms);
  CHECK(wait(Phase::playing, 250ms) && devices == 2 && decoders == 1);
  CHECK(pinned == unsigned(!id.empty()));
  CHECK(p.position == moving + played(p) && p.frame != before.frame);
  CHECK(p.frame->pts > moving && p.frame->pts <= p.position);

  CHECK(session.pause() && wait(Phase::paused));
  const auto paused = p;
  CHECK(paused.position == moving + played(paused));
  CHECK(id.empty() ? session.reopen_output() : session.select_output(normal));
  ++generation;
  CHECK(wait(Phase::paused) && devices == 3 && decoders == 1);
  CHECK(pinned == unsigned(!id.empty()));
  CHECK(!p.metrics.played && p.position == paused.position && p.frame != paused.frame);
  CHECK(p.frame->pts == paused.position && p.frame->duration == 40ms - paused.position % 40ms);
  const auto still = p.frame;
  std::this_thread::sleep_for(150ms);
  CHECK(sample(false) && p.phase == Phase::paused && !p.metrics.played);
  CHECK(p.position == paused.position && p.frame == still);

  CHECK(session.play() && wait(Phase::playing, 250ms));
  CHECK(p.position == paused.position + played(p) && p.frame->pts > paused.position);
  CHECK(wait(Phase::ended) && !p.wants_play && p.position == 6s && devices == 3 && decoders == 1);
  const auto skipped = (paused.position.count() * 48'000 + 500'000) / 1'000'000;
  CHECK(p.metrics.played == p.metrics.submitted && p.metrics.played + skipped == 288'000);
  CHECK(p.frame->pts == 5960ms && p.frame->duration == 40ms && p.frame->rgba.size() == 320 * 180 * 4);
  // Only the last fixture picture fills the progress bar to column 303.
  CHECK(p.frame->rgba[4 * (157 * 320 + 303)] != 41);
  std::cout << "media.reopen " << backend << " muted=1 playing_us=" << moving.count()
            << " paused_us=" << paused.position.count() << " source=" << source << " generation=" << generation
            << " decoders=" << decoders.load() << " devices=" << devices.load() << " drained=" << p.metrics.played
            << " last_pts_us=" << p.frame->pts.count() << " pinned=" << pinned.load()
            << " hotplug=untested physical_sync=untested\n";
#undef CHECK
  return true;
}
} // namespace
#endif

int main() {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (enabled && std::string_view(enabled) == "1") {
#ifdef _WIN32
    const auto* dir = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
#else
    const auto* dir = std::getenv("CGPUI_MEDIA_FIXTURE");
#endif
    if (dir && *dir) {
      if (!exercise(dir)) return 1;
      const auto devices = list_devices();
      return devices && !devices->empty() && exercise(dir, devices->front().id) ? 0 : 1;
    }
  }
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE for muted output reopen\n";
#else
  std::cout << "SKIP: output reopen requires Windows MF/XAudio2, Linux AVI/PulseAudio or macOS AVI/CoreAudio\n";
#endif
  return 0;
}
