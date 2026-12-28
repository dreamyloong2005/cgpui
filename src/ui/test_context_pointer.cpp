#include "cgpui/ui/test_context.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace cgpui {

void TestContextCapability::dispatch_pointer_move(Point position) const {
  const auto id = runtime_id();
  const PlatformEvent event = PointerMoved{.position = position};
  if (id == context_->runtime.root_window_runtime_id()) {
    context_->runtime.handle_event(event);
  } else {
    context_->runtime.handle_native_additional_window_event(id, event);
  }
}

void TestContextCapability::dispatch_pointer_button(
    MouseButton button,
    bool pressed,
    Point position) const {
  const auto id = runtime_id();
  const PlatformEvent event = PointerButton{
      .button = button,
      .pressed = pressed,
      .position = position};
  if (id == context_->runtime.root_window_runtime_id()) {
    context_->runtime.handle_event(event);
  } else {
    context_->runtime.handle_native_additional_window_event(id, event);
  }
}

void TestContextCapability::dispatch_pointer_scroll(
    Point delta,
    Point position) const {
  const auto id = runtime_id();
  const PlatformEvent event = PointerScrolled{.delta = delta, .position = position};
  if (id == context_->runtime.root_window_runtime_id()) {
    context_->runtime.handle_event(event);
  } else {
    context_->runtime.handle_native_additional_window_event(id, event);
  }
}

} // namespace cgpui
