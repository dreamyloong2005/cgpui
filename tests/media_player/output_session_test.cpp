#include <iostream>

#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/session.hpp"
#include "cgpui/media/xaudio.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

bool exercise(const std::filesystem::path& directory) {
  MediaSession session(open_mf, open_xaudio);
  session.set_muted(true);
  session.set_volume(0);
  Playback p;
  auto fail = [&](int line, const char* check) {
    std::cerr << line << ": " << check << " phase=" << int(p.phase) << " generation=" << p.generation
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
      std::this_thread::sleep_for(1ms);
    } while (Clock::now() < timeout);
    return false;
  };
  const auto paused = [&] { return p.phase == Phase::paused; };
  const auto playing = [&] { return p.phase == Phase::playing && p.metrics.played >= 4800; };

  session.open(directory / "sync.wav", true);
  CHECK(wait(playing) && p.position >= 100ms && !p.frame && p.waveform.size() == 256);
  CHECK(!p.metrics.silence_frames && p.waveform.front().high == 2048);
  CHECK(session.pause() && wait(paused));
  const auto at = p.position;
  std::this_thread::sleep_for(100ms);
  CHECK(session.status().position == at && session.play() && wait([&] { return p.position > at; }));

  session.open(directory / "sync.avi");
  CHECK(wait(paused) && p.frame && !p.position.count() && p.format.duration == 6s);
  CHECK(p.metrics.silence_frames == 0 || p.metrics.silence_frames == 96);
  const auto seeks_started = Clock::now();
  for (int i = 0; i < 100; ++i) {
    // Cross timecode boundaries both ways, including sub-frame targets.
    const auto target = ((i + 1) * 2719 % 6000) * 1ms;
    const auto generation = p.generation;
    CHECK(session.seek(target) && wait(paused));
    CHECK(p.generation == generation + 1 && p.position == target && !p.metrics.played && p.metrics.submitted);
    CHECK(p.frame && p.frame->pts == target && p.frame->duration == 40ms - target % 40ms);
    const auto n = target / 40ms;
    const auto edge = 16 + 288 * (n + 1) / 150;
    CHECK(p.frame->rgba.size() == 320 * 180 * 4);
    const auto* pixel = p.frame->rgba.data() + 4 * (157 * 320 + edge);
    CHECK(pixel[-4] != 41 && (n == 149 || pixel[0] == 41));
  }
  const auto seek_ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - seeks_started);
  CHECK(session.seek(6s) && wait([&] { return p.phase == Phase::ended; }));
  const auto before = p.metrics;
  CHECK(session.play());
  std::vector<Time> errors;
  std::uint64_t previous = 0;
  const auto timeout = Clock::now() + 15s;
  while (Clock::now() < timeout) {
    p = session.status();
    CHECK(p.muted && p.volume == 0 && !p.error);
    if (p.phase == Phase::ended) break;
    if (p.phase == Phase::playing && p.metrics.played != previous) {
      CHECK(p.frame && p.metrics.played > previous);
      previous = p.metrics.played;
      CHECK(p.position == Time(previous * 1'000'000 / 48'000));
      errors.push_back(std::chrono::abs(p.position - p.frame->pts));
    }
    std::this_thread::sleep_for(2ms);
  }
  const auto& m = p.metrics;
  CHECK(p.phase == Phase::ended && p.position == 6s && !p.wants_play && p.frame && p.frame->pts == 5960ms);
  CHECK(m.played == 288000 && m.submitted == m.played && m.decoded_video - before.decoded_video == 150);
  CHECK(m.peak_buffers <= output_slots && m.peak_video_bytes <= 64 * 1024 * 1024 && errors.size() >= 100);
  const auto padding = m.silence_frames - before.silence_frames;
  CHECK((!padding || padding == 96) && m.trimmed_frames == before.trimmed_frames);
  std::ranges::sort(errors);
  const auto p95 = errors[(errors.size() * 95 - 1) / 100];
  std::cout << "media.sync MF/XAudio2 muted=1 seeks=100 seek_total_ms=" << seek_ms.count()
            << " played=" << m.played << " silence=" << padding << " samples=" << errors.size()
            << " clock_pts_abs_p95_us=" << p95.count() << " dropped=" << m.dropped_video - before.dropped_video
            << " underruns=" << m.underruns - before.underruns << " peak_buffers=" << m.peak_buffers
            << " peak_video_bytes=" << m.peak_video_bytes << '\n';
  CHECK(p95 <= 40ms);
  CHECK(session.play() && wait(playing));
  session.close();
  CHECK(wait([&] { return p.phase == Phase::closed && !p.frame && !p.metrics.played; }));
#undef CHECK
  return true;
}
} // namespace
#endif

int main() {
#ifdef _WIN32
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (enabled && std::string_view(enabled) == "1") {
    const auto* dir = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
    if (dir && *dir) return exercise(dir) ? 0 : 1;
  }
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE for the muted Windows playback test\n";
#else
  std::cout << "SKIP: Media Foundation and XAudio2 require Windows\n";
#endif
  return 0;
}
