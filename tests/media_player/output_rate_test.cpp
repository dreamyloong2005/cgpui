#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "cgpui/media/session.hpp"
#include "sync_timecode.hpp"
#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#elif defined(__APPLE__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/coreaudio.hpp"
#else
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <thread>
#include <vector>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

bool exercise(const std::filesystem::path& directory) {
#ifdef _WIN32
  constexpr auto backend = "MF/XAudio2";
  MediaSession session(open_mf, open_xaudio);
#elif defined(__APPLE__)
  constexpr auto backend = "AVI/CoreAudio";
  MediaSession session(open_avi, open_coreaudio);
#else
  constexpr auto backend = "AVI/PulseAudio";
  MediaSession session(open_avi, open_pulse);
#endif
  session.set_muted(true);
  session.set_volume(0);
  Playback p;
  // Both the start and the seek are frame-aligned. Verify the edge and flash, not just PTS.
  const auto timecode = [&] { return lab::media::probe::check_picture(lab::media::probe::Track::dib, p); };
  const auto fail = [&](int line, const char* check) {
    std::cerr << line << ": " << check << " phase=" << int(p.phase) << " rate=" << p.rate
              << " position_us=" << p.position.count() << " pts_us=" << (p.frame ? p.frame->pts.count() : -1)
              << " played=" << p.metrics.played << " submitted=" << p.metrics.submitted
              << " error=" << (p.error ? int(*p.error) : -1) << '\n';
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)
  const auto wait = [&](auto ready) {
    const auto timeout = Clock::now() + 5s;
    do {
      p = session.status();
      if (p.error || !p.muted || p.volume != 0) return false;
      if (ready()) return true;
      std::this_thread::sleep_for(2ms);
    } while (Clock::now() < timeout);
    return false;
  };
  const auto paused = [&] { return p.phase == Phase::paused && !p.wants_play; };
  session.open(directory / "sync.avi");
  CHECK(wait(paused) && p.rate == 1 && p.position == 0us && !p.metrics.played && p.metrics.submitted);
  CHECK(p.format.sample_rate == 48'000 && p.format.channels == 2 && p.format.duration == 6s &&
        p.format.width == 320 && p.format.height == 180 && timecode());
  auto generation = p.generation;
  Time base{};
  const auto measure = [&](const char* stage, float rate) {
    // Acknowledging a request isn't proof of a changed voice. Exclude
    // startup and in-flight processing passes, then time real PCM deltas.
    const auto initial = p.metrics.played;
    const auto warm = Clock::now() + 150ms;
    CHECK(wait([&] { return p.phase == Phase::playing && p.rate == rate &&
                            p.metrics.played > initial && Clock::now() >= warm; }));
    CHECK(p.generation == generation && timecode() && !session.set_rate(rate));
    const auto start = Clock::now();
    const auto before = p.metrics;
    auto previous = before.played;
    auto pts = p.frame->pts;
    auto now = start;
    std::vector<Time> lag;
    unsigned frames = 0;
    do {
      CHECK(wait([&] { return p.metrics.played != previous || p.phase == Phase::ended; }));
      now = Clock::now();
      CHECK(p.phase == Phase::playing && p.generation == generation && p.rate == rate && p.wants_play);
      CHECK(p.metrics.played > previous && p.metrics.played <= p.metrics.submitted);
      previous = p.metrics.played;
      CHECK(p.position == base + Time(previous * 1'000'000 / 48'000));
      CHECK(p.frame && p.frame->pts >= pts && p.frame->pts <= p.position);
      if (p.frame->pts != pts) {
        CHECK(timecode());
        ++frames;
        pts = p.frame->pts;
      }
      lag.push_back(p.position - pts);
    } while (now - start < 800ms);
    std::ranges::sort(lag);
    const auto p95 = lag[(lag.size() * 95 - 1) / 100];
    const auto seconds = std::chrono::duration<double>(now - start).count();
    const auto consumed = previous - before.played;
    const auto ratio = consumed / (48'000.0 * seconds);
    std::cout << "media.rate " << backend << " muted=1 physical_sync=untested stage=" << stage
              << " requested=" << rate << " measured=" << ratio << " wall_ms=" << seconds * 1000
              << " played_delta=" << consumed << " samples=" << lag.size() << " frame_changes=" << frames
              << " clock_pts_abs_p95_us=" << p95.count() << " dropped=" << p.metrics.dropped_video - before.dropped_video
              << " underruns=" << p.metrics.underruns - before.underruns << std::endl;
    // Allow for scheduling and endpoint quanta, but keep the three bands disjoint.
    CHECK(std::abs(ratio - rate) <= rate * 0.2 && lag.size() >= 10 && frames >= 5 && p95 <= 40ms);
    return true;
  };
  CHECK(session.play() && measure("normal", 1));
  CHECK(session.set_rate(0.5F) && measure("slow", 0.5F));
  CHECK(session.pause() && wait(paused) && p.rate == 0.5F);
  const auto stopped = p;
  std::this_thread::sleep_for(150ms);
  p = session.status();
  CHECK(paused() && p.position == stopped.position && p.metrics.played == stopped.metrics.played &&
        p.rate == 0.5F && p.frame == stopped.frame);
  CHECK(session.play() && measure("resume", 0.5F));
  CHECK(session.set_rate(2) && measure("fast", 2));
  CHECK(session.pause() && wait(paused) && p.rate == 2);
  base = 2s;
  ++generation;
  CHECK(session.seek(base) && wait(paused) && p.rate == 2 && p.generation == generation);
  CHECK(p.position == base && !p.metrics.played && p.metrics.submitted &&
        p.frame && p.frame->pts == base && timecode());
  CHECK(session.play() && measure("seek", 2));
  CHECK(wait([&] { return p.phase == Phase::ended; }));
  CHECK(p.position == 6s && !p.wants_play && p.metrics.played == 192'000 && p.metrics.submitted == p.metrics.played);
  CHECK(p.frame && p.frame->pts == 5960ms && timecode());
  std::cout << "media.rate pause=stable seek_us=" << base.count() << " drained=" << p.metrics.played
            << " last_pts_us=" << p.frame->pts.count() << '\n';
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
    if (dir && *dir) return exercise(dir) ? 0 : 1;
  }
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE for the muted playback rate test\n";
#else
  std::cout << "SKIP: playback rate test requires Windows MF/XAudio2, Linux AVI/PulseAudio or macOS AVI/CoreAudio\n";
#endif
  return 0;
}
