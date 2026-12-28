// Explicit opt-in real-time playback. No seek, loop or fake clock.
#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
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

#include <charconv>
#include <cstdlib>
#include <string_view>
#include <thread>

#include "long_metrics.hpp"

namespace long_probe {

bool play(const std::filesystem::path& file, unsigned seconds, std::weak_ptr<const VideoFrame>& last) {
  Pacing pacing;
#ifdef _WIN32
  MediaSession session(open_mf, measured(open_xaudio, pacing));
#elif defined(__APPLE__)
  MediaSession session(open_avi, measured(open_coreaudio, pacing));
#else
  MediaSession session(open_avi, measured(open_pulse, pacing));
#endif
  session.set_muted(true);
  session.set_volume(0);
  const std::chrono::seconds duration{seconds};
  const auto start = Clock::now();
  session.open(file, true);
  const auto generation = session.status().generation;
  Playback p;
  Samples samples;
  auto changed = start;
  auto checkpoint = start + 60s;
  std::uint64_t played = 0;
  const auto fail = [&](int line, const char* condition) {
    std::cerr << "media.long failed line=" << line << " check=" << condition
              << " phase=" << int(p.phase) << " error=" << (p.error ? int(*p.error) : -1)
              << " pts_us=" << (p.frame ? p.frame->pts.count() : -1) << '\n';
    progress(p, samples, start, pacing);
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)
  for (;;) {
    p = session.status();
    const auto now = Clock::now();
    const auto& m = p.metrics;
    CHECK(!p.error && p.muted && p.volume == 0 && p.rate == 1 && p.generation == generation && !m.stale);
    CHECK(now < start + duration + 60s && now - changed < 10s);
    CHECK(m.played >= played && m.played <= m.submitted && m.submitted <= seconds * 48000ULL);
    CHECK(m.peak_buffers <= output_slots && m.peak_video_bytes <= 64 * 1024 * 1024);
    if (p.phase == Phase::playing || p.phase == Phase::ended) {
      CHECK(p.format.duration == duration && p.format.sample_rate == 48000 && p.format.channels == 2);
      CHECK(p.format.width == 128 && p.format.height == 72);
      CHECK(p.position == Time(m.played * 1'000'000 / 48000));
      if (p.phase == Phase::ended) break;
      if (m.played != played) {
        CHECK(samples.check(p));
        changed = now;
        played = m.played;
      }
    }
    // Log on wall time even when a slow device barely moves its cursor.
    if (now >= checkpoint) {
      CHECK(progress(p, samples, start, pacing));
      checkpoint = now + 60s;
    }
    std::this_thread::sleep_for(3ms);
  }
  CHECK(progress(p, samples, start, pacing));
  const auto& m = p.metrics;
  CHECK(!p.wants_play && p.position == duration && m.played == m.submitted && m.played == seconds * 48000ULL);
  CHECK(m.decoded_video == seconds * 25 && p.frame && p.frame->pts == duration - 40ms && timecode(*p.frame));
#ifdef _WIN32
  CHECK(!m.silence_frames || m.silence_frames == 96); // Some MF readers omit 2 ms at the start.
#else
  CHECK(!m.silence_frames);
#endif
  CHECK(!m.trimmed_frames);
  CHECK(samples.count >= seconds * 10 && samples.codes >= seconds * 10 && samples.p95() <= 40ms);
  CHECK(Clock::now() - start >= duration - 500ms);
  last = p.frame;
  p.frame.reset();
  session.close();
  const auto closed = session.status();
  CHECK(closed.phase == Phase::closed && !closed.frame && !closed.metrics.played);
#undef CHECK
  return true;
}

} // namespace long_probe
#endif

int main(int argc, char** argv) {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  unsigned seconds = 1800;
  if (argc == 3 && std::string_view(argv[1]) == "--seconds") {
    const std::string_view value = argv[2];
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, seconds);
    if (result.ec != std::errc{} || result.ptr != end || seconds < 1 || seconds > 1800) return 2;
  } else if (argc != 1) {
    std::cerr << "Usage: lab_media_long [--seconds 6]\n";
    return 2;
  }
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
#ifdef _WIN32
  const auto* root = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
  constexpr auto backend = "MF/XAudio2";
#elif defined(__APPLE__)
  const auto* root = std::getenv("CGPUI_MEDIA_FIXTURE");
  constexpr auto backend = "AVI/CoreAudio";
#else
  const auto* root = std::getenv("CGPUI_MEDIA_FIXTURE");
  constexpr auto backend = "AVI/PulseAudio";
#endif
  if (!enabled || std::string_view(enabled) != "1" || !root || !*root) {
    std::cerr << "Set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE to the directory containing long.avi\n";
    return 2;
  }
  std::cout << "media.long start " << backend << " muted=1 seconds=" << seconds
            << " rate=1 physical_sync=untested";
  if (!long_probe::resources()) return 1;
  std::weak_ptr<const cgpui::media::VideoFrame> last;
  const bool ok = long_probe::play(std::filesystem::path(root) / "long.avi", seconds, last);
  // The MediaSession destructor joined the worker and destroyed both backends.
  std::cout << "media.long joined=1 frame_released=" << last.expired();
  return long_probe::resources() && last.expired() && ok ? 0 : 1;
#else
  std::cerr << "lab_media_long requires Windows, Linux or macOS\n";
  return 2;
#endif
}
