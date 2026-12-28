#include "ui_internal.hpp"
#include "runtime_task_group_internal.hpp"

#include <algorithm>
#include <mutex>
#include <utility>

namespace cgpui {

bool TaskGroup::retire() {
  auto* runtime = attached_runtime();
  if (!runtime) return false;
  // Captures can re-enter the runtime or install a replacement in *this.
  // Release them only after unlocking and detaching the old facade.
  std::vector<TaskCompletionCallback> callbacks;
  if (!runtime->state_->tasks.task_group_store_->retire(*runtime, id_, callbacks)) return false;
  runtime_ = nullptr;
  runtime_lifetime_.reset();
  id_ = {};
  window_runtime_id_ = {};
  return true;
}

bool WindowRuntime::RuntimeTaskGroupStore::retire(
    WindowRuntime& runtime, TaskGroupId id, std::vector<TaskCompletionCallback>& callbacks) {
  auto& state = runtime.state_->tasks;
  std::lock_guard lock(state.tasks_mutex_);
  const auto group = std::ranges::find(records_, id, &Record::id);
  if (group == records_.end() || group->parent_id.value || !group->child_ids.empty()) return false;
  if (!group->task_ids.empty()) {
    callbacks.reserve(group->task_ids.size());
    // IDs are appended in allocation order. A batch already taken by
    // drain_task_completions and late workers also resolve by ID, never by
    // position, so erasing the records makes their lookups harmless.
    std::erase_if(state.task_completion_queue_, [&](const RuntimeTaskCompletion& completion) {
      return std::ranges::binary_search(group->task_ids, completion.id.value, {}, &TaskId::value);
    });
    for (auto& task : state.tasks_) {
      if (task.group_id != id) continue;
      if (!task.completed && task.cancellation_requested) task.cancellation_requested->store(true);
      if (task.callback) callbacks.push_back(std::exchange(task.callback, {}));
    }
    std::erase_if(state.tasks_, [id](const RuntimeTask& task) { return task.group_id == id; });
  }
  records_.erase(group);
  return true;
}

} // namespace cgpui
