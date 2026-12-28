#include "runtime_route_scope_internal.hpp"

#include <utility>

namespace cgpui {
namespace {
// Synchronous UI callbacks only. Compare the actual route slot, not a window
// number: IDs can repeat across runtimes and A -> B -> A must preserve A.
thread_local RuntimeRouteScope* active_route = nullptr;
} // namespace

RuntimeRouteScope::RuntimeRouteScope(std::optional<EventRoute>& slot, bool& dispatching)
    : slot_(slot), parent_(active_route), dispatching_(dispatching),
      previous_(std::exchange(dispatching, true)) {
  for (auto* outer = parent_; outer; outer = outer->parent_) {
    if (&outer->slot_ != &slot_) continue;
    // Keep the optional engaged and the outer ancestry buffers alive. The
    // caller assigns its new route in place immediately after entering.
    saved_ = std::move(slot_);
    break;
  }
  active_route = this;
}

void RuntimeRouteScope::routed() {
  if (active_route != this) return;
  active_route = parent_;
  dispatching_ = previous_;
}

RuntimeRouteScope::~RuntimeRouteScope() {
  routed();
  // Closing a child clears its route. Never resurrect it or undo input changes.
  if (saved_ && slot_) *slot_ = std::move(*saved_);
}

} // namespace cgpui
