#include "runtime_state_internal.hpp"
#include "cgpui/ui/test_context.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace cgpui {

void TestContextCapability::advance_time(std::uint64_t delta_ms) const {
  context_->runtime.advance_time(delta_ms);
}

void TestContextCapability::run_until_parked() const {
  WindowRuntime& runtime = context_->runtime;
  for (int iteration = 0; iteration < 1024 && !runtime.state_->core.should_quit_;
       ++iteration) {
    if (!WindowRuntime::RuntimeScheduleState::has_ready_work(*runtime.state_)) return;
    context_->runtime.handle_wakeup();
  }
}

void TestContextCapability::advance_time_until_parked(
    std::uint64_t delta_ms) const {
  context_->runtime.advance_time(delta_ms);
  run_until_parked();
}

bool TestContextCapability::cancel_timer(TimerId id) const {
  return context_->runtime.cancel_timer(id);
}

bool TestContextCapability::complete_task(TaskId id) const {
  return context_->runtime.complete_task(id);
}

void TestContextCapability::drain_task_completions() const {
  context_->runtime.drain_task_completions();
}

} // namespace cgpui
