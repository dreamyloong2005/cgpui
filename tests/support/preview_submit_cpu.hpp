#pragma once

#include <chrono>
#include <cstdint>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__)
#include <time.h>
#endif

namespace submit_trace {
// Read only the calling thread. A successful zero delta is not a failed
// sample: accounting may advance in ticks longer than the native call.
inline bool thread_ns(std::uint64_t& out) noexcept {
#if defined(_WIN32)
  FILETIME created{}, exited{}, kernel{}, user{};
  if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user)) return false;
  const auto ticks = [](FILETIME t) {
    return (std::uint64_t{t.dwHighDateTime} << 32) | t.dwLowDateTime;
  };
  out = (ticks(kernel) + ticks(user)) * 100;
#elif defined(__linux__)
  timespec time{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time)) return false;
  out = std::uint64_t(time.tv_sec) * 1'000'000'000 + time.tv_nsec;
#else
  return false;
#endif
  return true;
}

struct CpuBracket {
  using Clock = std::chrono::steady_clock;
  Clock::time_point opened = Clock::now();
  std::uint64_t start{};
  bool valid = thread_ns(start);

  bool finish(std::uint64_t& cpu, std::uint64_t& span) const noexcept {
    std::uint64_t end{};
    if (!valid || !thread_ns(end) || end < start) return false;
    span = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - opened).count();
    cpu = end - start;
    return true;
  }
};
} // namespace submit_trace
