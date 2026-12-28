#pragma once

#include "cycle_regions.hpp"
#include "cycle_video.hpp"
#include "cgpui/media/session.hpp"
#include "cgpui/media/xaudio.hpp"

#include <chrono>
#include <cstdlib>
#include <psapi.h>
#include <string_view>
#include <thread>

namespace cycle_session {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

inline bool once(const std::filesystem::path& file, cycle_video::Observation& video, bool paused) {
  MediaSession session(open_mf, open_xaudio);
  session.set_volume(0);
  session.set_muted(true);
  session.open(file, !paused);
  const auto deadline = Clock::now() + 5s;
  do {
    const auto s = session.status();
    if (s.error || !s.muted || s.volume || s.phase == Phase::ended) return false;
    const bool ready = paused ? s.phase == Phase::paused && !s.metrics.played && !s.wants_play :
                                s.phase == Phase::playing && s.metrics.played && s.wants_play;
    if (ready && s.frame) {
      if (s.metrics.submitted <= s.metrics.played || !GetModuleHandleW(L"xaudio2_9.dll")) return false;
      video.decoded = s.metrics.decoded_video;
      video.peak_bytes = s.metrics.peak_video_bytes;
      video.displayed = s.frame;
      session.close();
      return session.status().phase == Phase::closed;
    }
    std::this_thread::sleep_for(2ms);
  } while (Clock::now() < deadline);
  return false;
}

inline bool sample(int cycles, int idle_ms = 100, bool trimmed = false) {
  PROCESS_MEMORY_COUNTERS_EX memory{};
  HEAP_SUMMARY heap{sizeof(HEAP_SUMMARY)};
  DWORD handles{};
  const auto process = GetCurrentProcess();
  if (!HeapSummary(GetProcessHeap(), 0, &heap) || !GetProcessHandleCount(process, &handles) ||
      !GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
    return false;
  std::cout << "media.cycles joined=" << cycles << " idle_ms=" << idle_ms << " handles=" << handles
            << " default_heap_live=" << heap.cbAllocated << " default_heap_commit=" << heap.cbCommitted
            << " private=" << memory.PrivateUsage << " resident=" << memory.WorkingSetSize
            << " peak_resident=" << memory.PeakWorkingSetSize << '\n';
  const auto* regions = std::getenv("CGPUI_MEDIA_CYCLE_REGIONS");
  return !regions || std::string_view(regions) != "1" || cycle_regions::report(cycles, idle_ms, trimmed);
}

} // namespace cycle_session
