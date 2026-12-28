#pragma once

#include <chrono>
#include <cstdint>
#include <utility>
#ifdef CGPUI_PREVIEW_THREAD_CPU
#include "preview_submit_cpu.hpp"
#endif

// Test-only, on the UI thread. A valid sample has exactly one native
// submission between frame callbacks. This is CPU wall time, not GPU time.
namespace submit_trace {
using Clock = std::chrono::steady_clock;
struct Sample {
  std::uint64_t wall{}, bracket{}, cpu{};
  void write(auto& out) const {
    out << ' ' << wall;
#ifdef CGPUI_PREVIEW_THREAD_CPU
    out << ' ' << bracket << ' ' << cpu;
#endif
  }
};
inline thread_local std::uint64_t calls{};
inline thread_local Sample sample{};

struct Scope {
#ifdef CGPUI_PREVIEW_THREAD_CPU
  CpuBracket bracket;
#endif
  Clock::time_point start = Clock::now();
  ~Scope() noexcept {
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    ++calls;
    sample.wall = ns.count();
#ifdef CGPUI_PREVIEW_THREAD_CPU
    if (!bracket.finish(sample.cpu, sample.bracket)) sample = {};
#endif
  }
};

inline Sample take() noexcept {
  return std::exchange(calls, 0) == 1 ? sample : Sample{};
}
} // namespace submit_trace
