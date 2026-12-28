#include "images_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::resources {

void ImagePool::State::bind_owner(const WindowRuntimeContext& cx) {
  // A window-bound task group drops completions when that window closes.
  // Every ticket must finish even if its originating window no longer exists.
  if (!group.id().value) group = cx.runtime.create_task_group();
  const auto next = cx.current_window().runtime_id();
  if (owner == next) return;

  // Invalidations belong to the renderer that received the upload. Keep
  // only its slot IDs until we can flush there again, never its context.
  if (owner.value) {
    for (auto& [_, entry] : cache)
      if (std::exchange(entry.uploaded, false)) retired.push_back(entry.image.id);
    if (!retired.empty()) parked.emplace(owner.value, std::exchange(retired, {}));
    std::erase_if(parked, [&](const auto& item) {
      return !Window(cx.runtime, WindowRuntimeId{item.first}).active();
    });
    if (auto prior = parked.extract(next.value)) retired = std::move(prior.mapped());
  }
  owner = next;
}

void ImagePool::State::finish_uploads(bool progressed) {
  auto pending = std::exchange(upload_wake, {});
  if (!pending || !progressed) return;
  // Window borrows the runtime. A detached task group returns an empty
  // token; never consult the old window after shutdown or retirement.
  const auto shutdown = group.runtime_shutdown_token();
  if (!shutdown.stop_possible() || shutdown.stop_requested()) return;
  pending->with_context([this](const WindowRuntimeContext& cx) { signal(cx); });
}

void ImagePool::State::signal(const WindowRuntimeContext& cx) {
  if (std::exchange(wake, true)) return;
  // Ownership may change again between task completion and the deferred wake.
  cx.runtime.defer([weak = weak_from_this()](const WindowRuntimeContext& frame) {
    if (auto self = weak.lock()) {
      self->wake = false;
      const Window target(frame.runtime, self->owner);
      if (!target.active()) return;
      ++self->counters.wakeups;
      target.request_render();
    }
  });
}

} // namespace cgpui::resources
