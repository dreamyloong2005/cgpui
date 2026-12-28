#include "submission.hpp"
#include "../support/frame_pool.hpp"
#include "../support/frame_wait_test_support.hpp"

#include <iostream>
#include <thread>

namespace lab::filters {
namespace {
bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}
} // namespace

bool submit(cgpui::Renderer& renderer, const std::function<void(cgpui::RenderFrame&)>& draw, Capture capture) {
  return cgpui_test::with_frame_pool([&] {
    auto frame = cgpui_test::wait_for_test_frame(renderer, {std::this_thread::get_id(), true});
    if (!ok(frame) || !*frame) return false;
    if (capture != Capture::none && !ok((*frame)->request_pixel_capture())) return false;
    (*frame)->clear({0, 0, 0, 1});
    draw(**frame);
    const auto result = (*frame)->present();
    if (capture == Capture::none) return ok(result);
    if (capture == Capture::reject) {
      if (result) return false;
      std::cout << "filter rejected: " << result.error().message << '\n';
      if (result.error().code != cgpui::ErrorCode::invalid_argument ||
          !result.error().message.contains("budget")) return false;
    } else if (!ok(result)) return false;
    const auto* pixels = renderer.last_frame_pixels();
    return pixels && pixels->valid();
  }) != 0;
}

} // namespace lab::filters
