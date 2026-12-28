#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

#include <chrono>

namespace lab::scene3d::probe {

// One admission deadline per frame, including time spent in the event loop.
class TargetAdmission {
 public:
  using Clock = std::chrono::steady_clock;
  cgpui::Result<std::unique_ptr<cgpui::RenderFrame>> try_begin(
      cgpui::Renderer& renderer, bool capture, Clock::time_point now = Clock::now());
  bool pending() const;

 private:
  Clock::time_point start;
  cgpui::Error last_{};
  unsigned attempts_ = 0;
};

// For short synchronous checks, not the 448-frame sequence or WindowRuntime.
cgpui::Result<std::unique_ptr<cgpui::RenderFrame>> begin_target_frame(
    cgpui::Renderer& renderer, bool capture);

} // namespace lab::scene3d::probe
