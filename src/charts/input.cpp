#include "chart_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::charts {

bool Chart::has_focus(const WindowRuntimeContext& cx) const {
  return state_->ready && state_->element.value &&
         cx.input_state().keyboard_focus_element_owner == state_->element;
}

EventResult Chart::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  const auto* capture = std::get_if<PointerCaptureChanged>(&event);
  const auto* move = std::get_if<PointerMoved>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const bool left = button && button->button == MouseButton::left;
  const bool escape = key && key->action == KeyAction::pressed && key->key_code == 27;
  const bool lost = (focus && !focus->focused) || (capture && !capture->captured);
  if (s.compact) {
    const bool active = cx.input.focused && has_focus(cx);
    if (!active || (focus && !focus->focused)) s.brush_preedit = false;
    if (const auto* ime = std::get_if<ImeComposition>(&event)) {
      s.brush_preedit = active && ime->phase == ImeCompositionPhase::update && !ime->text.empty();
      return EventResult::unhandled();
    }
  }
  auto& view = s.viewport;
  if (s.drag) {
    const auto drag = *s.drag;
    const bool cancel = lost || escape || !s.ready;
    const bool finish = left && !button->pressed;
    if (!cancel && !finish && !move) return EventResult::unhandled();
    view.show(drag.view);
    if (!cancel) {
      s.pointer = move ? move->position : button->position;
      if (s.compact) {
        const auto value = [&](float x) {
          return Scale(drag.view).value(std::clamp((x - s.plot.origin.x) / s.plot.size.width, 0.0F, 1.0F));
        };
        const auto a = value(drag.x), b = value(s.pointer->x);
        set_selection(Range{std::min(a, b), std::max(a, b)});
      } else view.pan((drag.x - s.pointer->x) / s.plot.size.width);
    } else {
      s.selection = drag.selection;
      s.pointer.reset();
    }
    if (cancel || finish) {
      s.drag.reset();
      cx.release_pointer(s.element);
    }
  } else if (!s.ready) {
    return EventResult::unhandled();
  } else if (lost || std::holds_alternative<PointerExited>(event)) {
    if (!s.pointer && !(s.keyboard_pick && focus)) return EventResult::unhandled();
    s.clear_pick();
    cx.request_render();
    return EventResult::unhandled();
  } else if (move) {
    if (contains(s.plot, move->position)) s.pointer = move->position;
    else if (s.pointer || s.keyboard_pick) s.clear_pick();
    else return EventResult::unhandled();
    s.pick();
    cx.request_render();
    return EventResult::unhandled(); // Other widgets may also need to clear hover.
  } else if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
    if (s.compact || !contains(s.plot, wheel->position) || !wheel->delta.y) return EventResult::unhandled();
    s.clear_pick();
    s.pointer = wheel->position;
    const auto anchor = (wheel->position.x - s.plot.origin.x) / s.plot.size.width;
    const auto delta = wheel->delta.y / (wheel->precise ? 180.0 : 3.0);
    view.zoom(std::exp2(std::clamp(delta, -4.0, 4.0)), anchor);
  } else if (left && button->pressed) {
    const auto p = button->position;
    if (contains(s.plot, p)) {
      s.clear_pick();
      s.pointer = p;
      if (button->click_count >= 2) {
        view.reset();
        s.selection.reset();
      }
      else {
        s.drag = detail::Drag{p.x, view.visible(), s.selection};
        cx.capture_pointer(s.element);
      }
    } else {
      if (s.compact) return EventResult::unhandled();
      const auto trace = std::ranges::find_if(s.traces, [&](const auto& t) { return contains(t.legend, p); });
      if (trace == s.traces.end()) return EventResult::unhandled();
      s.toggle(static_cast<std::size_t>(trace - s.traces.begin()));
      s.clear_pick();
    }
    cx.request_keyboard_focus(s.element);
  } else if (key && key->action == KeyAction::pressed && has_focus(cx) &&
             !key->modifiers.control && !key->modifiers.alt && !key->modifiers.super) {
    if (s.compact && key->key_code != 36 && !escape) {
      if (key->modifiers.shift || !cx.input.focused || cx.input.pointer_captured ||
          cx.input.dragging || s.brush_preedit || !s.step_brush(key->key_code))
        return EventResult::unhandled();
      cx.request_render();
      return EventResult::consumed_event();
    }
    if (key->modifiers.shift && key->key_code >= 37 && key->key_code <= 40) {
      if (!s.step_pick(key->key_code)) return EventResult::unhandled();
      cx.request_render();
      return EventResult::consumed_event();
    }
    switch (key->key_code) {
      case 36: view.reset(); s.selection.reset(); break;
      case 37: view.pan(-0.2); break;
      case 38: view.zoom(2); break;
      case 39: view.pan(0.2); break;
      case 40: view.zoom(0.5); break;
      case 27: s.clear_pick(); break;
      default:
        if (key->key_code < '1' || key->key_code > '4' || !s.toggle(key->key_code - '1'))
          return EventResult::unhandled();
    }
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::charts
