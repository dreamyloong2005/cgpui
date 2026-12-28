#include "target_frame.hpp"

#include <chrono>
#include <iostream>
#include <thread>

namespace lab::scene3d::probe {

bool TargetAdmission::pending() const { return attempts_ != 0; }

cgpui::Result<std::unique_ptr<cgpui::RenderFrame>> TargetAdmission::try_begin(
    cgpui::Renderer& renderer, bool capture, Clock::time_point now) {
  using namespace std::chrono;
  if (!attempts_) start = now;
  const auto report = [&](const char* stage, const cgpui::Error& error) {
    std::cerr << "scene3d.targets stage=" << stage << " attempts=" << attempts_
              << " elapsed_ms=" << duration_cast<milliseconds>(now - start).count()
              << " capture=" << capture << " code=" << int(error.code) << ": " << error.message << '\n';
  };
  if (now >= start + 3s) {
    report("begin", last_);
    attempts_ = 0;
    return std::unexpected(last_);
  }
  ++attempts_;
  auto frame = renderer.begin_frame();
  if (!frame && frame.error().code == cgpui::ErrorCode::frame_not_ready) {
    last_ = frame.error();
    return frame;
  }
  if (!frame) report("begin", frame.error());
  else if (capture) {
    if (auto result = (*frame)->request_pixel_capture(); !result) {
      report("capture", result.error());
      attempts_ = 0;
      return std::unexpected(result.error());
    }
  }
  attempts_ = 0;
  return frame;
}

cgpui::Result<std::unique_ptr<cgpui::RenderFrame>> begin_target_frame(
    cgpui::Renderer& renderer, bool capture) {
  TargetAdmission admission;
  for (;;) {
    auto frame = admission.try_begin(renderer, capture);
    if (!admission.pending()) return frame;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

} // namespace lab::scene3d::probe
