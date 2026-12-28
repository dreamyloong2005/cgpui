#include "probe_loop.hpp"

namespace lab::scene3d::probe {

void next_probe_frame(const cgpui::ViewContext& cx) {
  // Leave time for Metal to release an in-flight slot between pressure frames.
  (void)cx.schedule_timer(16, [](const auto& frame) { frame.request_render(); });
}

} // namespace lab::scene3d::probe
