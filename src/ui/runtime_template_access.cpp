#include "ui_internal.hpp"

namespace cgpui {

ElementTree* WindowRuntime::mutable_element_tree() {
  return state_->elements.owned_element_tree_.get();
}

ElementTree* WindowRuntime::mutable_element_tree(WindowRuntimeId window) {
  if (normalize_window_context_id(window) == root_window_runtime_id()) return mutable_element_tree();
  const auto* record = find_window_runtime_record(window);
  return record && record->active ? element_tree_for_record(*record) : nullptr;
}

std::shared_ptr<detail::CrossThreadEntityQueueState> WindowRuntime::cross_thread_entity_queue() const {
  return state_->tasks.cross_thread_entity_queue_;
}

} // namespace cgpui
