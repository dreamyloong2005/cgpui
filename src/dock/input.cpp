#include "host_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <cmath>
#include <utility>

namespace cgpui {

void DockHost::State::update(Point p) {
  if (!press || press->close) return;
  if (!press->dragging && std::hypot(p.x - press->origin.x, p.y - press->origin.y) < 5) return;
  press->dragging = true;
  if (contains(bounds, p)) target = pick(press->panel, p);
  else if (options.outside) target = options.outside(press->panel, p);
  else target = {};
  if (options.preview_changed) options.preview_changed(target);
}

void DockHost::State::release(const WindowRuntimeContext& cx, std::optional<Point> point) {
  if (point) update(*point);
  const auto held = *press;
  press.reset();
  const auto drop = std::exchange(target, {});
  if (options.preview_changed) options.preview_changed({});
  cx.release_pointer(held.capture);
  cx.request_render();
  if (!point || held.revision != session.revision()) return;
  if (held.close) {
    const auto& strip = strips.at(held.group);
    const auto index = strip.tab_at(*point);
    if (index && strip.tabs()[*index].id == held.panel && contains(strip.close_rect(*index), *point))
      session.close(held.panel);
  } else if (!held.dragging) {
    session.select(held.panel);
    cx.request_keyboard_focus(held.capture);
  } else if (drop) {
    if (!drop->window) session.detach(held.panel, drop->bounds);
    else if (session.layout().window_of(drop->drop.group) == drop->window)
      session.move(held.panel, drop->drop);
  }
}

bool DockHost::cancel_drag(const WindowRuntimeContext& cx) {
  if (state_->press) {
    state_->release(cx, {});
    return true;
  }
  for (auto& [id, divider] : state_->dividers) {
    if (!divider.splitter.dragging_divider()) continue;
    divider.splitter.handle_event(PointerCaptureChanged{.captured = false}, cx);
    return true;
  }
  return false;
}

EventResult DockHost::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* left = button && button->button == MouseButton::left ? button : nullptr;
  if (s.press) {
    const auto* capture = std::get_if<PointerCaptureChanged>(&event);
    const auto* focus = std::get_if<WindowFocused>(&event);
    if (s.press->revision != s.session.revision() || (capture && !capture->captured) ||
        (focus && !focus->focused) || (key && key->key_code == 27)) {
      s.release(cx, {});
    } else if (left && !left->pressed) {
      s.release(cx, left->position);
    } else if (const auto* moved = std::get_if<PointerMoved>(&event)) {
      s.update(moved->position);
      cx.request_paint();
    }
    return EventResult::consumed_event();
  }
  if (key && s.shortcut(*key, cx)) {
    cx.request_render();
    return EventResult::consumed_event();
  }
  if (key && key->modifiers.control) return EventResult::unhandled();
  for (auto& [id, divider] : s.dividers)
    if (divider.splitter.handle_event(event, cx).consumed) return EventResult::consumed_event();
  for (auto& [id, strip] : s.strips) {
    if (left && left->pressed) {
      const auto index = strip.tab_at(left->position);
      if (!index) continue;
      const auto& tab = strip.tabs()[*index];
      const bool close = tab.closable && contains(strip.close_rect(*index), left->position);
      if (!close && left->click_count >= 2) {
        s.session.select(tab.id);
        s.session.maximize(id);
        cx.request_render();
      } else {
        s.press = State::Press{tab.id, id, strip.element_id(), left->position,
                               s.session.revision(), close};
        cx.capture_pointer(strip.element_id());
      }
      return EventResult::consumed_event();
    }
    if (strip.handle_event(event, cx).consumed) return EventResult::consumed_event();
  }
  if (left && left->pressed) {
    for (const auto& pane : s.panes)
      if (pane.active && contains(pane.content, left->position)) {
        s.session.select(pane.active);
        cx.request_render();
        break;
      }
  }
  return EventResult::unhandled();
}

} // namespace cgpui
