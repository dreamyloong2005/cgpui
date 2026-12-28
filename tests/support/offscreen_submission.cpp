#include "offscreen_submission.hpp"
#include "frame_pool.hpp"
#include "frame_wait_test_support.hpp"

#include <iostream>
#include <thread>

namespace native_probe {
namespace {
bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

bool presented(const cgpui::Result<void>& result, Capture capture, const Submission& request) {
  if (capture == Capture::none || capture == Capture::reference) return ok(result);
  if (result) return false;
  const auto& error = result.error();
  std::cout << request.label << ".rejected " << error.message << '\n';
  if (!error.message.contains(request.target.empty() ? request.label : request.target)) return false;
  if (capture == Capture::reject_target)
    return error.code == cgpui::ErrorCode::unsupported_platform &&
           error.message.starts_with("Missing ") && error.message.ends_with(" target");
  return error.code == cgpui::ErrorCode::invalid_argument && error.message.ends_with(" target budget exceeded");
}
} // namespace

bool Submission::operator()(cgpui::Renderer& renderer, Capture capture,
                            const std::function<bool(cgpui::RenderFrame&)>& draw) const {
  return cgpui_test::with_frame_pool([&] {
    auto frame = cgpui_test::wait_for_test_frame(renderer, {std::this_thread::get_id(), true});
    if (!ok(frame) || !*frame) return false;
    if (capture != Capture::none && !ok((*frame)->request_pixel_capture())) return false;
    (*frame)->clear(clear);
    if (!draw(**frame) || !presented((*frame)->present(), capture, *this)) return false;
    frame->reset();
    if (capture == Capture::none) return true;
    const auto* pixels = renderer.last_frame_pixels();
    return pixels && pixels->valid();
  }) != 0;
}

} // namespace native_probe
