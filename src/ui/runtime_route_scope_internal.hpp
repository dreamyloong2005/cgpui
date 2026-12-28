#pragma once

#include "cgpui/ui/runtime_events.hpp"

namespace cgpui {

// Each writer of a live event route has a stack frame. A callback can dispatch
// another event on the same window, even while walking the element ancestry.
class RuntimeRouteScope {
 public:
  RuntimeRouteScope(std::optional<EventRoute>& slot, bool& dispatching);
  RuntimeRouteScope(const RuntimeRouteScope&) = delete;
  RuntimeRouteScope& operator=(const RuntimeRouteScope&) = delete;
  ~RuntimeRouteScope();

  // The result is ready. Observers may now dispatch an independent event.
  void routed();

 private:
  std::optional<EventRoute>& slot_;
  std::optional<EventRoute> saved_;
  RuntimeRouteScope* parent_;
  bool& dispatching_;
  bool previous_;
};

} // namespace cgpui
