#include "runtime_state_internal.hpp"
#include "runtime_async_io_internal.hpp"
#include "runtime_cross_thread_entity_internal.hpp"

#include <algorithm>
#include <mutex>

namespace cgpui {

// A non-consuming snapshot for the UI thread. Never acquire two producer
// locks together or invoke application callbacks under a queue lock.
bool WindowRuntime::RuntimeScheduleState::has_ready_work(const RuntimeState& state) {
  const auto& scheduling = state.scheduling;
  if (!scheduling.deferred_callbacks_.empty() || scheduling.deferred_redraw_request_ ||
      scheduling.child_redraws_.ready()) return true;
  if (scheduling.next_frame_redraw_requested_ && !scheduling.rendering_frame_ &&
      !scheduling.dispatching_followup_) return true;
  if (std::ranges::any_of(scheduling.timers_, [&](const RuntimeTimer& timer) {
        return timer.callback && timer.due_ms <= scheduling.current_time_ms_;
      })) return true;
  const auto& tasks = state.tasks;
  {
    std::lock_guard lock(tasks.tasks_mutex_);
    if (!tasks.task_completion_queue_.empty()) return true;
  }
  return tasks.async_io_registry_->has_completions() ||
         tasks.cross_thread_entity_queue_->has_operations();
}

} // namespace cgpui
