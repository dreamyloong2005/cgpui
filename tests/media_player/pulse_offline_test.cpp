// An unavailable local server in this test process only. No daemon is
// stopped, started or reconfigured. Opt-in recovery uses the real default.
#include <iostream>

#if defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#include "cgpui/media/session.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool offline(const std::filesystem::path& file, bool restore) {
  const char* env = std::getenv("PULSE_SERVER");
  const bool had_server = env != nullptr;
  const std::string server = had_server ? env : "";
  // /dev/null is not a directory, and the driver disables autospawn.
  CHECK(setenv("PULSE_SERVER", "unix:/dev/null/cgpui-test", 1) == 0);
  CHECK(pulse_devices() == std::unexpected(Error::unavailable));
  CHECK(open_pulse_device({1s, 48000, 2}, "missing") == std::unexpected(Error::unavailable));
  std::atomic<unsigned> decoders{}, attempts{};
  MediaSession session(
      [&](const auto& path, auto stop) { ++decoders; return open_avi(path, stop); },
      [&](Format format) { ++attempts; return open_pulse(format); });
  session.set_volume(0);
  session.set_muted(true);
  session.open(file, true);
  Playback p;
  const auto wait = [&](Phase phase) {
    const auto until = Clock::now() + 5s;
    do {
      p = session.status();
      if (!p.muted || p.volume != 0 || p.metrics.played) return false;
      if (p.phase == phase) return true;
      if (p.error) return false;
      std::this_thread::sleep_for(2ms);
    } while (Clock::now() < until);
    return false;
  };
  CHECK(wait(Phase::failed) && p.error == Error::unavailable && p.output_lost && !p.wants_play);
  const auto initial = p;
  CHECK(!session.play() && session.reopen_output() && wait(Phase::failed) && p.output_lost);
  CHECK(p.source == initial.source && p.generation == initial.generation + 1 && attempts == 2 && decoders == 1);
  std::cout << "media.offline unavailable=2 source_retained=1 autoplay_cancelled=1\n";
  if (!restore) {
    std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 to reconnect to the real server\n";
    return true;
  }
  // The worker has released the failed client and is waiting for a new
  // request. Restore this process's original selection before retrying.
  CHECK((had_server ? setenv("PULSE_SERVER", server.c_str(), 1) : unsetenv("PULSE_SERVER")) == 0);
  CHECK(session.reopen_output() && wait(Phase::paused));
  CHECK(p.source == initial.source && p.generation == initial.generation + 2 && attempts == 3 && decoders == 1);
  CHECK(!p.output_lost && !p.wants_play && !p.error && p.position == 0us && p.frame && p.frame->pts == 0us);
  CHECK(p.metrics.submitted && !p.metrics.silence_frames && !p.metrics.trimmed_frames);
  std::cout << "media.offline default_reopened=1 paused=1 muted=1 played=0 submitted=" << p.metrics.submitted
            << " physical_hotplug=untested\n";
  return true;
}
} // namespace
#endif

int main() {
#if defined(__linux__) && !defined(__ANDROID__)
  const auto* dir = std::getenv("CGPUI_MEDIA_FIXTURE");
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (dir && *dir)
    return offline(std::filesystem::path(dir) / "sync.avi", enabled && std::string_view(enabled) == "1") ? 0 : 1;
#endif
  std::cout << "SKIP: Linux and CGPUI_MEDIA_FIXTURE required for the offline endpoint test\n";
  return 0;
}
