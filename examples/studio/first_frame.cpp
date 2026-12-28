#include "first_frame.hpp"

#if defined(__linux__)
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <time.h>
#endif

namespace lab::studio {
void report_first_frame() {
#if defined(__linux__)
  timespec now{};
  const auto status = clock_gettime(CLOCK_MONOTONIC, &now);
  const auto* enabled = std::getenv("CGPUI_STUDIO_FIRST_FRAME");
  if (!enabled || std::string_view(enabled) != "1") return;
  // A redraw can be delivered again before the native loop finishes quitting.
  static std::atomic_flag emitted;
  if (emitted.test_and_set(std::memory_order_relaxed)) return;
  if (status != 0) {
    std::perror("Studio first-frame clock");
    return;
  }
  const auto ns = static_cast<long long>(now.tv_sec) * 1'000'000'000 + now.tv_nsec;
  std::printf("studio-first-frame-v1 %lld\n", ns);
#endif
}
} // namespace lab::studio
