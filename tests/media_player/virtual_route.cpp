// The harness owns a private PulseAudio server, checks its sink inputs and
// removes sink B. This process only enumerates and plays muted local media.
#include <iostream>

#if defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#include "cgpui/media/session.hpp"
#include "private_pulse.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <poll.h>
#include <string>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

bool next() {
  pollfd input{0, POLLIN, 0};
  std::string line;
  return poll(&input, 1, 10'000) == 1 && std::getline(std::cin, line) && line == "next";
}

bool route(const std::filesystem::path& file, std::weak_ptr<const VideoFrame>& last, bool paused) {
  std::atomic<unsigned> decoders{}, a{}, b{};
  Playback p;
  const auto fail = [&](int line, const char* check) {
    std::cerr << "route.failed line=" << line << " check=" << check << " phase=" << int(p.phase)
              << " source=" << p.source << " generation=" << p.generation << " position_us=" << p.position.count()
              << " played=" << p.metrics.played << " submitted=" << p.metrics.submitted
              << " wants_play=" << p.wants_play << " lost=" << p.output_lost << " muted=" << p.muted
              << " error=" << (p.error ? int(*p.error) : -1) << " decoders=" << decoders.load()
              << " opens_a=" << a.load() << " opens_b=" << b.load() << '\n';
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)
  const auto devices = pulse_devices();
  CHECK(devices && devices->size() == 2);
  CHECK(std::ranges::count(*devices, "cgpui_a", &OutputDevice::id) == 1);
  CHECK(std::ranges::count(*devices, "cgpui_b", &OutputDevice::id) == 1);
  const auto sink_a = [&](Format f) { ++a; return open_pulse_device(f, "cgpui_a"); };
  const auto sink_b = [&](Format f) { ++b; return open_pulse_device(f, "cgpui_b"); };
  MediaSession session([&](const auto& path, auto stop) { ++decoders; return open_avi(path, stop); }, sink_a);
  session.set_muted(true);
  session.set_volume(0);
  session.open(file, true);
  p = session.status();
  const auto source = p.source;
  auto generation = p.generation;
  const auto wait = [&](Phase expected) {
    const auto deadline = Clock::now() + 10s;
    do {
      p = session.status();
      if (p.source != source || p.generation != generation || !p.muted || p.volume != 0 ||
          p.metrics.played > p.metrics.submitted || p.phase == Phase::ended) return false;
      if (p.phase == Phase::failed)
        return expected == Phase::failed && p.error == Error::unavailable && p.output_lost &&
               !p.frame && !p.wants_play && !p.needs_poll() && decoders == 1;
      if (p.error || p.output_lost) return false;
      if (p.phase == expected && p.frame && p.metrics.submitted && decoders == 1) {
        if (expected == Phase::paused) return !p.needs_poll() && !p.wants_play;
        if (expected == Phase::playing && p.wants_play && p.metrics.played > 4800)
          return p.frame->pts <= p.position && p.position < p.frame->pts + p.frame->duration;
      }
      std::this_thread::sleep_for(3ms);
    } while (Clock::now() < deadline);
    return false;
  };
  CHECK(source && wait(Phase::playing) && a == 1 && b == 0);
  CHECK(p.format.duration == 6s && p.format.sample_rate == 48'000 && p.format.channels == 2);
  const auto first = p.position;
  std::cout << "route.ready a" << std::endl;
  CHECK(next());
  CHECK(session.select_output(sink_b));
  ++generation;
  CHECK(wait(Phase::playing) && a == 1 && b == 1 && p.position >= first + 100ms);
  if (paused) CHECK(session.pause() && wait(Phase::paused) && p.metrics.played > 4800);
  const auto second = p.position;
  std::cout << (paused ? "route.paused b" : "route.ready b") << std::endl;
  if (paused) {
    // A fully paused session does not pump the endpoint in the background.
    // The next request must observe the removal without advancing the clock.
    CHECK(next() && !session.status().needs_poll() && session.play());
  }

  // During playback, loss must be detected without a command or a seek.
  CHECK(wait(Phase::failed) && p.position >= second && a == 1 && b == 1);
  CHECK(!paused || p.position == second);
  const auto stopped = p.position;
  CHECK(!session.play() && session.reopen_output());
  ++generation;
  CHECK(wait(Phase::failed) && a == 1 && b == 2 && p.position == stopped);
  CHECK(!p.metrics.played && !p.metrics.submitted && !session.play());
  CHECK(session.select_output(sink_a));
  ++generation;
  CHECK(wait(Phase::paused) && a == 2 && b == 2 && p.position == stopped && p.frame->pts == stopped);
  CHECK(!p.metrics.played && !p.wants_play && session.play());
  CHECK(wait(Phase::playing) && p.position >= stopped + 100ms && a == 2 && b == 2);
  std::cout << "route.ready recovered" << std::endl;
  CHECK(next());
  last = p.frame;
  session.close();
  p = session.status();
  CHECK(p.phase == Phase::closed && !p.source && !p.frame && !p.needs_poll() && !p.error);
  CHECK(p.generation == generation + 1 && !p.metrics.played && !p.metrics.submitted && decoders == 1);
  return true;
#undef CHECK
}
} // namespace
#endif

int main(int argc, char** argv) {
#if defined(__linux__) && !defined(__ANDROID__)
  const bool paused = argc == 2 && std::string_view(argv[1]) == "--paused";
  if (!paused && argc != 1) return 2;
  const auto directory = private_pulse::env("CGPUI_MEDIA_FIXTURE");
  std::error_code ec;
  if (private_pulse::env("CGPUI_TEST_PRIVATE_PULSE") != "1" || !private_pulse::socket_ready() ||
      directory.empty() || !std::filesystem::is_regular_file(std::filesystem::path(directory) / "sync.avi", ec)) {
    std::cerr << "Requires CGPUI_TEST_PRIVATE_PULSE=1, a private absolute Unix socket and sync.avi\n";
    return 2;
  }
  std::weak_ptr<const VideoFrame> last;
  if (!route(std::filesystem::path(directory) / "sync.avi", last, paused)) return 1;
  if (!last.expired()) {
    std::cerr << "route.failed frame retained after session join\n";
    return 1;
  }
  std::cout << "route.ok virtual=1 hotplug=untested" << std::endl;
  return 0;
#else
  std::cerr << "Private PulseAudio route test requires Linux\n";
  return 2;
#endif
}
