#include "ui_internal.hpp"
#include "runtime_async_io_internal.hpp"
#include <utility>

namespace cgpui {

AsyncIoHook WindowRuntime::RuntimeAsyncIoRegistry::create(
    WindowRuntime& runtime,
    TaskPriority priority,
    AsyncIoCompletionCallback callback) {
  std::lock_guard lock(mutex_);
  if (closed_) return {};
  const AsyncIoId id{next_id_++};
  auto state = std::make_shared<detail::AsyncIoHookState>();
  state->runtime = &runtime;
  state->id = id;
  records_.try_emplace(id.value, priority, std::move(callback), state);
  return AsyncIoHook(id, std::move(state));
}

bool WindowRuntime::RuntimeAsyncIoRegistry::notify(
    AsyncIoId id,
    AsyncIoResult result) {
  std::lock_guard lock(mutex_);
  const auto record = records_.find(id.value);
  if (record == records_.end() || record->second.state->status.load() !=
      detail::AsyncIoHookStatus::active) {
    return false;
  }
  completions_.push_back(Completion{
      .id = id,
      .priority = record->second.priority,
      .result = std::move(result),
      .state = record->second.state,
  });
  record->second.state->status.store(detail::AsyncIoHookStatus::queued);
  return true;
}

bool WindowRuntime::RuntimeAsyncIoRegistry::cancel(
    AsyncIoId id, AsyncIoCompletionCallback& retired_callback) {
  std::lock_guard lock(mutex_);
  auto record = records_.extract(id.value);
  if (record.empty()) return false;
  // AsyncIoHook::cancel holds the state lock and retires the callback after it.
  auto& state = *record.mapped().state;
  state.runtime = nullptr;
  retired_callback.swap(record.mapped().callback);
  if (state.status.exchange(detail::AsyncIoHookStatus::cancelled) ==
      detail::AsyncIoHookStatus::queued) {
    std::erase_if(completions_, [id](const Completion& value) { return value.id == id; });
  }
  return true;
}

bool WindowRuntime::RuntimeAsyncIoRegistry::has_completions() const {
  std::lock_guard lock(mutex_);
  return !completions_.empty();
}

std::vector<WindowRuntime::RuntimeAsyncIoRegistry::Completion>
WindowRuntime::RuntimeAsyncIoRegistry::take_completions() {
  std::lock_guard lock(mutex_);
  std::vector<Completion> completions;
  completions.swap(completions_);
  return completions;
}

AsyncIoCompletionCallback WindowRuntime::RuntimeAsyncIoRegistry::complete(
    const Completion& completion) {
  const auto state = completion.state.lock();
  if (!state) return {};
  Records::node_type retired;
  {
    // Same order as notify/cancel. Leave the record visible to shutdown
    // until any producer using the runtime to post its wakeup has returned.
    std::lock_guard state_lock(state->mutex);
    std::lock_guard lock(mutex_);
    retired = records_.extract(completion.id.value);
    if (retired.empty()) return {}; // cancelled after take_completions()
    state->runtime = nullptr;
    state->status.store(detail::AsyncIoHookStatus::complete);
  }
  return std::move(retired.mapped().callback);
}

void WindowRuntime::RuntimeAsyncIoRegistry::shutdown() {
  Records retired;
  {
    std::lock_guard lock(mutex_);
    closed_ = true;
    retired.swap(records_);
    completions_.clear();
  }
  for (const auto& [id, record] : retired) {
    const auto& state = record.state;
    std::lock_guard lock(state->mutex);
    state->runtime = nullptr;
    state->status.store(detail::AsyncIoHookStatus::cancelled);
  }
}

AsyncIoHook WindowRuntime::create_async_io_hook(
    AsyncIoCompletionCallback callback) {
  return create_async_io_hook(TaskPriority::normal, std::move(callback));
}

AsyncIoHook WindowRuntime::create_async_io_hook(
    TaskPriority priority,
    AsyncIoCompletionCallback callback) {
  return state_->tasks.async_io_registry_->create(*this, priority, std::move(callback));
}

bool WindowRuntime::notify_async_io(AsyncIoId id, AsyncIoResult result) {
  if (!state_->tasks.async_io_registry_->notify(id, std::move(result))) return false;
  // Workers must not read the UI thread's window or quit flags. handle_wakeup
  // checks those on the runtime thread before draining completions.
  state_->core.application_.request_wakeup();
  return true;
}

bool WindowRuntime::cancel_async_io(
    AsyncIoId id, AsyncIoCompletionCallback& retired_callback) {
  return state_->tasks.async_io_registry_->cancel(id, retired_callback);
}

} // namespace cgpui
