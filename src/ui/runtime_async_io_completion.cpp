#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_async_io_internal.hpp"
#include "runtime_task_priority_internal.hpp"

namespace cgpui {

void WindowRuntime::drain_async_io_completions() {
  std::vector<RuntimeAsyncIoRegistry::Completion> completions =
      state_->tasks.async_io_registry_->take_completions();
  for (const TaskPriority priority : runtime_task_priorities_descending) {
    for (const auto& completion : completions) {
      if (completion.priority != priority) continue;
      AsyncIoCompletionCallback callback =
          state_->tasks.async_io_registry_->complete(completion);
      if (callback) {
        detail::AsyncScope source(state_->diagnostics, AsyncOrigin::io, completion.id.value);
        callback(context(), completion.result);
      }
    }
  }
}

} // namespace cgpui
