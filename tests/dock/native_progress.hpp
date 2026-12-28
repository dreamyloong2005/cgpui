#pragma once

#include "cgpui/ui/runtime_context.hpp"

#include <chrono>

namespace dock_test {

// Owned by the probe for the entire runtime. Only the explicit close check
// schedules a frame. Reentrant callbacks cannot extend a phase's deadline.
class NativeProgress {
 public:
  using Clock = std::chrono::steady_clock;
  void frame(bool nested, bool root);
  [[nodiscard]] bool check_close_on_root(cgpui::WindowRuntime& runtime);
  void advance(int phase, int cycles, Clock::time_point now);
  [[nodiscard]] bool stalled(Clock::time_point now) const;
  void report(const cgpui::ViewContext& cx) const;

 private:
  Clock::time_point changed_ = Clock::now();
  int phase_ = 0, cycles_ = 0;
  unsigned primary_ = 0, child_ = 0, nested_root_ = 0, nested_child_ = 0;
};
} // namespace dock_test
