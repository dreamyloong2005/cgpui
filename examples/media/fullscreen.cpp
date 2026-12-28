#include "scene.hpp"

#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_context.hpp"

namespace lab::media {
using namespace cgpui;

EventResult Scene::display_key(const PlatformEvent& event, const ViewContext& cx) {
  using Display = PlatformWindowDisplayState;
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!key || key->action != KeyAction::pressed || key->repeated ||
      key->modifiers.alt || key->modifiers.control || key->modifiers.super || key->modifiers.shift ||
      cx.input_state().pointer_captured) return EventResult::unhandled();
  const auto current = cx.platform_window.lifecycle_state().display_state;
  const bool leaving = current == Display::fullscreen;
  if (key->key_code != 'F' && !(leaving && key->key_code == 27)) return EventResult::unhandled();
  if (!leaving) restore_maximized_ = current == Display::maximized;
  // The Cocoa adapter uses a toggle. Other backends take the desired state.
  auto target = Display::fullscreen;
#ifndef __APPLE__
  if (leaving) target = restore_maximized_ ? Display::maximized : Display::normal;
#endif
  // Win32 can synchronously resize the surface. Never reenter rendering in
  // the middle of input dispatch or assume a request is a confirmed state.
  cx.defer([current, target](const ViewContext& next) {
    if (next.platform_window.lifecycle_state().display_state == current &&
        next.platform_window.request_display_state(target)) next.request_render();
  });
  return EventResult::consumed_event();
}

} // namespace lab::media
