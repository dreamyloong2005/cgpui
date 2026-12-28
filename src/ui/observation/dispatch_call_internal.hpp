#pragma once

#include "dispatch_internal.hpp"

#include <chrono>

namespace cgpui::detail {

// Delay all timing, metadata construction and stack bookkeeping until opt-in.
// The callback itself stays at the routing site and is called exactly once.
class DispatchCall {
 public:
  template<class Handler>
  static EventResult element(DispatchScope* scope, ElementId id, const ElementEventContext& cx,
                             Handler&& invoke) {
    if (!scope || scope->sealed_) return invoke();
    const bool target = id == cx.target_element_id;
    const auto stage = cx.gesture == ElementGestureKind::click
        ? (target ? DispatchStage::click_target : DispatchStage::click_bubble)
        : (target ? DispatchStage::target : DispatchStage::bubble);
    DispatchCall call(*scope);
    return call.finish({stage, id, {}, {}, invoke()});
  }

  template<class Handler>
  static EventResult view(DispatchScope* scope, ViewId id, Handler&& invoke) {
    if (!scope || scope->sealed_) return invoke();
    DispatchCall call(*scope);
    return call.finish({DispatchStage::view, {}, id, {}, invoke()});
  }

  template<class Handler>
  static EventResult action(DispatchScope* scope, std::optional<WindowRuntimeId> window, ActionScope kind,
                            std::optional<ViewId> view, std::optional<ElementId> element, Handler&& invoke) {
    if (!scope || scope->sealed_ || scope->window_ != window) return invoke();
    DispatchCall call(*scope);
    return call.finish({DispatchStage::action, element, view, kind, invoke()});
  }

  template<class Handler>
  static EventResult accessibility(DispatchScope* scope, ElementId id, Handler&& invoke) {
    if (!scope || scope->sealed_) return invoke();
    DispatchCall call(*scope);
    return call.finish({DispatchStage::accessibility, id, {}, {}, invoke()});
  }

 private:
  explicit DispatchCall(DispatchScope& scope);
  ~DispatchCall();
  DispatchCall(const DispatchCall&) = delete;
  DispatchCall& operator=(const DispatchCall&) = delete;
  EventResult finish(DispatchStep step);

  DispatchScope& scope_;
  DispatchInvalidation requests_ = DispatchInvalidation::none;
  DispatchInvalidation* outer_;
  std::chrono::steady_clock::time_point start_;
};

} // namespace cgpui::detail
