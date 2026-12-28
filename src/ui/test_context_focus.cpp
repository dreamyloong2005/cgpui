#include "cgpui/ui/test_context.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace cgpui {

void TestContextCapability::dispatch_window_activation(bool active) const {
  const auto id = runtime_id();
  const PlatformEvent event = WindowActivated{.active = active};
  if (id == context_->runtime.root_window_runtime_id()) {
    context_->runtime.handle_event(event);
  } else {
    context_->runtime.handle_native_additional_window_event(id, event);
  }
}

void TestContextCapability::dispatch_window_focus(bool focused) const {
  const auto id = runtime_id();
  const PlatformEvent event = WindowFocused{.focused = focused};
  if (id == context_->runtime.root_window_runtime_id()) {
    context_->runtime.handle_event(event);
  } else {
    context_->runtime.handle_native_additional_window_event(id, event);
  }
}

void TestContextCapability::focus(ElementId element_id) const {
  const Window window = context_->current_window();
  if (window.runtime_id() == context_->runtime.root_window_runtime_id()) {
    context_->runtime.request_keyboard_focus(element_id);
  } else if (window.active()) {
    context_->request_keyboard_focus(element_id);
  }
}

void TestContextCapability::release_focus(ElementId element_id) const {
  const Window window = context_->current_window();
  if (window.runtime_id() == context_->runtime.root_window_runtime_id()) {
    context_->runtime.release_keyboard_focus(element_id);
  } else if (window.active()) {
    context_->release_keyboard_focus(element_id);
  }
}

} // namespace cgpui
