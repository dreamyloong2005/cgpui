#include "ui_internal.hpp"
#include "runtime_task_group_internal.hpp"

#include <mutex>
#include <vector>

namespace cgpui {

std::size_t TaskGroup::forget_completed_tasks() {
  auto* runtime = attached_runtime();
  if (!runtime) return 0;
  return runtime->state_->tasks.task_group_store_->forget_completed_tasks(*runtime, id_);
}

std::size_t WindowRuntime::RuntimeTaskGroupStore::forget_completed_tasks(
    WindowRuntime& runtime, TaskGroupId group_id) {
  auto& state = runtime.state_->tasks;
  std::lock_guard lock(state.tasks_mutex_);
  auto* group = find(group_id);
  if (!group || group->task_ids.empty()) return 0;

  // drain_task_completions moves the callback out before marking completed.
  // Its queue holds IDs, not iterators, so a callback can retire itself.
  const auto removed = std::erase_if(state.tasks_, [group_id](const RuntimeTask& task) {
    return task.group_id == group_id && task.completed;
  });
  if (removed) {
    // Rebuild only this group's direct index in order, reusing its capacity.
    group->task_ids.clear();
    for (const auto& task : state.tasks_) {
      if (task.group_id == group_id) group->task_ids.push_back(task.id);
    }
  }
  return removed;
}

} // namespace cgpui
