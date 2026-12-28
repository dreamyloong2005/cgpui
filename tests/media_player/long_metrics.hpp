#pragma once

#include "long_pacing.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <map>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include "long_resources_macos.hpp"
#else
#include "long_resources_linux.hpp"
#endif

namespace long_probe {

// The 16 cells and the flash are decoded from the actual returned RGBA
// pixels. A fresh timestamp on an old frame must not pass this check.
inline bool timecode(const VideoFrame& frame) {
  if (frame.pts < 0us || frame.pts % 40ms != 0us || frame.duration != 40ms ||
      frame.rgba.size() != 128 * 72 * 4) return false;
  const auto number = frame.pts / 40ms;
  using RGB = std::array<unsigned, 3>;
  const auto rgb = [&](unsigned x, unsigned y) {
    const auto* p = frame.rgba.data() + 4 * (y * 128 + x);
    return RGB{p[0], p[1], p[2]};
  };
  constexpr RGB white{255, 255, 255}, black{}, muted{41, 57, 78};
  for (unsigned i = 0; i < 16; ++i)
    if (rgb(10 + i * 4, 56) != ((number >> i) & 1 ? white : black)) return false;
  return rgb(105, 53) == (number % 25 ? muted : white);
}

struct Samples {
  std::map<Time, std::size_t> offsets;
  std::size_t count = 0, codes = 0;
  Time last_pts{-1};

  bool check(const Playback& p) {
    if (!p.frame || p.frame->pts > p.position || p.frame->pts < last_pts) return false;
    if (last_pts != p.frame->pts) {
      if (!timecode(*p.frame)) return false;
      last_pts = p.frame->pts;
      ++codes;
    }
    ++offsets[std::chrono::abs(p.position - last_pts)];
    ++count;
    return true;
  }

  Time p95() const {
    std::size_t total = 0;
    for (const auto& [delay, n] : offsets) {
      total += n;
      if (total * 100 >= count * 95) return delay;
    }
    return Time{-1};
  }
};

#ifdef _WIN32
inline bool resources() {
  PROCESS_MEMORY_COUNTERS_EX memory{};
  DWORD handles{};
  const auto process = GetCurrentProcess();
  if (!GetProcessHandleCount(process, &handles) ||
      !GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
    return false;
  std::cout << " handles=" << handles << " private=" << memory.PrivateUsage
            << " resident=" << memory.WorkingSetSize << " peak_resident=" << memory.PeakWorkingSetSize
            << std::endl;
  return true;
}
#endif

inline bool progress(const Playback& p, const Samples& samples, Clock::time_point start, Pacing& pacing) {
  const auto& m = p.metrics;
  const auto window = pacing.take();
  const auto elapsed = std::chrono::duration_cast<Time>(Clock::now() - start);
  std::cout << "media.long " << (p.phase == Phase::ended ? "ended" : "progress")
            << " elapsed_ms=" << elapsed.count() / 1000 << " wall_minus_position_us=" << (elapsed - p.position).count()
            << " position_us=" << p.position.count() << " played=" << m.played << " submitted=" << m.submitted
            << " silence=" << m.silence_frames << " trimmed=" << m.trimmed_frames
            << " decoded=" << m.decoded_video << " timecodes=" << samples.codes
            << " samples=" << samples.count << " clock_pts_abs_p95_us=" << samples.p95().count()
            << " dropped=" << m.dropped_video << " underruns=" << m.underruns
            << " peak_buffers=" << m.peak_buffers << " peak_video_bytes=" << m.peak_video_bytes;
  if (m.output_starvations) std::cout << " output_starvations=" << *m.output_starvations;
  std::cout << " polls=" << window.polls << " advances=" << window.advances << " failed_polls=" << window.failed
            << " poll_ge_25ms=" << window.slow_polls << " gap_ge_25ms=" << window.late_polls
            << " max_poll_us=" << window.max_poll.count() << " max_gap_us=" << window.max_gap.count()
            << " max_cursor_gap_us=" << window.max_cursor_gap.count();
  return resources();
}
} // namespace long_probe
