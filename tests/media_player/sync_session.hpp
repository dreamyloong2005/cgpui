#pragma once

#include "sync_timecode.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace lab::media::probe {

struct SessionRun {
  enum class Backend { pulse, coreaudio };
  cgpui::media::OpenOutput output;
  Backend backend;
  bool exercise(const std::filesystem::path& path, cgpui::media::OpenDecoder decode, Track track) const;
};

inline bool SessionRun::exercise(
    const std::filesystem::path& path, cgpui::media::OpenDecoder decode, Track track) const {
  using namespace cgpui::media;
  using namespace std::chrono_literals;
  using Clock = std::chrono::steady_clock;
  const bool video = track != Track::sound;
  const bool pulse = backend == Backend::pulse;
  MediaSession session(decode, output);
  session.set_muted(true);
  session.set_volume(0);
  Playback p;
  const auto fail = [&](int line, const char* check) {
    std::cerr << path.filename() << ':' << line << ": " << check << " phase=" << int(p.phase)
              << " position_us=" << p.position.count() << " pts_us=" << (p.frame ? p.frame->pts.count() : -1)
              << " played=" << p.metrics.played << " submitted=" << p.metrics.submitted
              << " error=" << (p.error ? int(*p.error) : -1) << '\n';
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)
  const auto sample = [&] {
    p = session.status();
    return !p.error && p.muted && p.volume == 0 && p.rate == 1 && p.metrics.played <= p.metrics.submitted;
  };
  const auto wait = [&](auto ready) {
    const auto deadline = Clock::now() + 5s;
    do {
      if (!sample()) return false;
      if (ready()) return true;
      std::this_thread::sleep_for(2ms);
    } while (Clock::now() < deadline);
    return false;
  };
  const auto paused = [&] { return p.phase == Phase::paused && !p.wants_play; };
  if (track == Track::mjpeg) CHECK(mjpeg_sync::fixture(path));
  session.open(path);
  CHECK(wait(paused) && !p.metrics.played && p.metrics.submitted && p.position == 0us);
  CHECK(p.format.duration == 6s && p.format.sample_rate == 48000 && p.format.channels == 2);
  CHECK(p.waveform.size() == 256 && p.waveform.front().low == -2048 && p.waveform.front().high == 2048);
  PlaybackMetrics before{};
  // Preserve PulseAudio's sequential WAV/FLAC controls. On macOS also
  // exercise independent AudioFile seeks, not just the AVI demuxer.
  if (video || !pulse) {
    const auto picture = [&] { return video ? check_picture(track, p) : !p.frame; };
    CHECK(picture() && (!video || p.frame->pts == 0us));
    CHECK(session.play() && wait([&] { return p.phase == Phase::playing && p.metrics.played >= 9600; }));
    CHECK(session.pause() && wait(paused) && picture());
    const auto stopped = p;
    std::this_thread::sleep_for(150ms);
    CHECK(sample() && paused() && p.position == stopped.position && p.frame == stopped.frame &&
          p.metrics.played == stopped.metrics.played);
    CHECK(session.play() && wait([&] { return p.metrics.played >= stopped.metrics.played + 4800; }));
    CHECK(p.position > stopped.position && picture() && (!video || p.frame->pts > stopped.frame->pts));
    CHECK(session.pause() && wait(paused));
    const auto seek = [&](Time target) {
      const auto generation = p.generation;
      CHECK(session.seek(target) && wait(paused) && p.generation == generation + 1);
      CHECK(p.position == target && !p.metrics.played && p.metrics.submitted && p.source == stopped.source);
      CHECK(!p.metrics.silence_frames && !p.metrics.trimmed_frames);
      if (!video) return !p.frame;
      return check_picture(track, p, target % 40ms) && p.frame->pts == target;
    };
    const auto started = Clock::now();
    for (int i = 1; i <= 100; ++i) {
      const auto at = (i * 2719 % 6000) * 1ms;
      CHECK(seek(at % 40ms == 0ms ? at + 1ms : at));
    }
    const auto total = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started);
    before = p.metrics;
    CHECK(seek(0s));
    std::cout << (pulse ? "media.pulse " : "media.coreaudio ")
              << (track == Track::mjpeg ? "mjpeg" : video ? "avi" : "wav")
              << " paused=stable resumed=ok seeks=100 seek_total_ms=" << total.count()
              << (video ? " pixels=verified" : " pixels=not_applicable") << " silence=0 trimmed=0 rewind=ok\n";
  }

  // Count each distinct output clock advance only once through EOF.
  const auto generation = p.generation;
  const auto start = Clock::now();
  CHECK(session.play());
  std::uint64_t previous = 0;
  std::vector<Time> lag;
  Time last_pts{-1};
  unsigned samples = 0, pictures = 0;
  while (Clock::now() - start < 15s) {
    CHECK(sample() && p.generation == generation && p.metrics.played >= previous);
    CHECK(p.position == Time(p.metrics.played * 1'000'000 / 48'000));
    if (video) {
      CHECK(p.frame && p.frame->pts >= last_pts && p.frame->pts <= p.position);
      if (last_pts != p.frame->pts) {
        CHECK(check_picture(track, p));
        ++pictures;
        last_pts = p.frame->pts;
      }
    } else CHECK(!p.frame);
    if (p.metrics.played != previous) {
      ++samples;
      previous = p.metrics.played;
      if (video) lag.push_back(p.position - last_pts);
    }
    if (p.phase == Phase::ended) break;
    std::this_thread::sleep_for(2ms);
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
  const auto& m = p.metrics;
  const auto decoded = m.decoded_video - before.decoded_video;
  std::ranges::sort(lag);
  const auto p95 = lag.empty() ? Time{-1} : lag[(lag.size() * 95 - 1) / 100];
  std::cout << (pulse ? "media.pulse file=" : "media.coreaudio file=")
            << path.filename().string() << " muted=1 rate=1 physical_sync=untested"
            << " wall_ms=" << elapsed.count() << " played=" << m.played << " submitted=" << m.submitted
            << " samples=" << samples << " decoded=" << decoded << " pictures=" << pictures
            << " dropped=" << m.dropped_video - before.dropped_video << " underruns=" << m.underruns - before.underruns
            << " peak_buffers=" << m.peak_buffers << " peak_video_bytes=" << m.peak_video_bytes;
  if (pulse) {
    CHECK(m.output_starvations.has_value());
    std::cout << " output_starvations=" << *m.output_starvations;
  } else {
    CHECK(!m.output_starvations.has_value());
    std::cout << " output_starvations=unavailable";
  }
  if (video) std::cout << " clock_pts_abs_p95_us=" << p95.count();
  std::cout << std::endl;
  CHECK(p.phase == Phase::ended && !p.wants_play && p.position == 6s && elapsed >= 5s && elapsed <= 9s);
  CHECK(m.played == 288000 && m.submitted == m.played && samples >= 50 && m.peak_buffers <= output_slots);
  CHECK(m.silence_frames == before.silence_frames && m.trimmed_frames == before.trimmed_frames);
  CHECK(m.peak_video_bytes <= 64 * 1024 * 1024 && decoded == (video ? 150U : 0U));
  if (video) CHECK(last_pts == 5960ms && pictures >= 50 && !lag.empty() && p95 <= 40ms);
  session.close();
  CHECK(wait([&] { return p.phase == Phase::closed && !p.frame && !p.metrics.played; }));
#undef CHECK
  return true;
}

} // namespace lab::media::probe
