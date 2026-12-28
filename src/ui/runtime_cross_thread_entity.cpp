#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_cross_thread_entity_internal.hpp"

namespace cgpui {

void WindowRuntime::drain_cross_thread_entity_operations() {
  while (!state_->core.should_quit_) {
    std::vector<detail::CrossThreadEntityOperation> operations =
        state_->tasks.cross_thread_entity_queue_->take_operations();
    if (operations.empty()) return;
    for (auto& operation : operations) {
      if (operation) {
        detail::AsyncScope source(state_->diagnostics, AsyncOrigin::entity);
        operation(context());
      }
    }
  }
}

} // namespace cgpui
