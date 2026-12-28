#include "images_internal.hpp"
#include "priority_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::resources {

// A snapshot includes visible images, prefetched neighbours, fallbacks and
// errors. Hits, retries, camera changes and window transfers never extend it.
void ImagePool::State::arm_expiry(const WindowRuntimeContext& cx) {
  if (expiry_runtime) return; // includes registration in progress
  const auto generation = ++expiry_generation;
  const auto weak = weak_from_this();
  expiry_runtime = &cx.runtime;
  const auto timer = cx.runtime.schedule_timer(limits.cache_lifetime_ms,
      [weak, generation](const WindowRuntimeContext& frame) {
        auto self = weak.lock();
        if (!self || self->expiry_generation != generation) return;
        self->expiry = {};
        self->expiry_runtime = nullptr;
        self->expired = true;
        // Stop workers immediately. Do not free pixels that a PaintList may
        // still borrow. The next update retires them before planning any hits.
        self->queue.reset();
        if (!self->plan.empty() && detail::on_screen(self->plan.front().priority))
          self->signal(frame);
      });
  // The platform can deliver the wake, reset the pool, register a replacement
  // or destroy the view before schedule_timer returns. Never restore that id.
  if (auto current = weak.lock(); current && current->expiry_generation == generation) {
    if (!current->expired) current->expiry = timer;
    if (!timer.value) current->expiry_runtime = nullptr;
  } else if (timer.value) {
    (void)cx.runtime.cancel_timer(timer);
  }
}

void ImagePool::State::cancel_expiry() {
  ++expiry_generation;
  expired = false;
  const auto id = std::exchange(expiry, {});
  auto* runtime = std::exchange(expiry_runtime, nullptr);
  if (!id.value || !runtime) return;
  const auto shutdown = group.runtime_shutdown_token();
  if (shutdown.stop_possible() && !shutdown.stop_requested())
    (void)runtime->cancel_timer(id);
}

} // namespace cgpui::resources
