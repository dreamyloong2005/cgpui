#include "grid_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
using namespace data_grid_detail;

bool DataGrid::has_focus(const WindowRuntimeContext& cx) const {
  return state_->element.value && cx.input_state().keyboard_focus_element_owner == state_->element;
}

EventResult DataGrid::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* left = button && button->button == MouseButton::left ? button : nullptr;
  const auto* lost = std::get_if<PointerCaptureChanged>(&event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  if (focus && !focus->focused) s.shift = false;
  // The editor owns its IME. If a host also routes preedit to the grid,
  // observe it without consuming text or treating its letters as commands.
  if (s.preedit && (!has_focus(cx) || (focus && !focus->focused))) s.preedit = false;
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    s.preedit = has_focus(cx) && cx.input.focused &&
                ime->phase == ImeCompositionPhase::update && !ime->text.empty();
    return EventResult::unhandled();
  }
  if (key) s.shift = key->key_code == 16 ? key->action == KeyAction::pressed : key->modifiers.shift;
  if (s.drag) {
    const auto drag = *s.drag;
    const bool cancel = (lost && !lost->captured) || (focus && !focus->focused) ||
                        (key && key->key_code == 27) || s.cancel_drag;
    const auto* moved = std::get_if<PointerMoved>(&event);
    const bool finish = left && !left->pressed;
    if (cancel || finish) {
      s.drag.reset();
      s.cancel_drag = false;
      cx.release_pointer(s.element);
    }
    if (!cancel && (moved || finish)) {
      const auto p = moved ? moved->position : left->position;
      if (drag.kind == Drag::Kind::width) {
        resize_column(drag.start.column, std::max(min_width, drag.extent + p.x - drag.origin.x));
      } else if (drag.kind == Drag::Kind::height) {
        resize_row(drag.start.row, std::max(min_height, drag.extent + p.y - drag.origin.y));
      } else if (drag.kind == Drag::Kind::select) {
        if (auto target = hit_test(p)) select(*target, true);
      } else if (finish && p.y >= s.bounds.origin.y && p.y < s.bounds.origin.y + header) {
        if (const auto* to = s.x.hit(p.x)) {
          if (to->index != drag.start.column) move_column(drag.start.column, to->index);
          else if (std::abs(p.x - drag.origin.x) < 4) s.toggle_sort(*this, to->index);
        }
      }
    }
  } else if (key) {
    const bool commands = cx.input.focused && !cx.input.pointer_captured && !cx.input.dragging && !s.preedit;
    if (!has_focus(cx) || !s.keyboard(*key, *this, commands)) return EventResult::unhandled();
  } else if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
    if (!contains(s.bounds, wheel->position)) return EventResult::unhandled();
    const double dx = wheel->delta.x + (s.shift ? wheel->delta.y : 0);
    scroll_to(s.x.scroll - dx * (wheel->precise ? 1 : 96),
              s.y.scroll - (s.shift ? 0 : wheel->delta.y) * (wheel->precise ? 1 : 3 * s.options.row_height));
  } else if (s.ready && left && left->pressed && contains(s.bounds, left->position)) {
    const auto p = left->position;
    const auto* col = s.x.hit(p.x);
    const auto* row = s.y.hit(p.y);
    if (col && p.y < s.bounds.origin.y + header) {
      const auto edge = col->start + s.x.axis.extent(col->index);
      const auto kind = edge - p.x <= 6 ? Drag::Kind::width : Drag::Kind::column;
      s.drag = Drag{kind, {0, col->index}, p, s.x.axis.extent(col->index)};
    } else if (row && p.x < s.bounds.origin.x + gutter &&
               row->start + s.y.axis.extent(row->index) - p.y <= 6) {
      s.drag = Drag{Drag::Kind::height, {row->index, 0}, p, s.y.axis.extent(row->index)};
    } else if (row && col && select({row->index, col->index}, s.shift)) {
      s.drag = Drag{Drag::Kind::select, {row->index, col->index}, p};
    } else return EventResult::unhandled();
    cx.request_keyboard_focus(s.element);
    cx.capture_pointer(s.element);
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui
