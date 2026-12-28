#include "chart_internal.hpp"

#include <utility>

namespace cgpui::charts {

std::string Chart::State::summary() const {
  const auto limits = [](Range range) {
    return tick_label(range.low, 0) + " to " + tick_label(range.high, 0);
  };
  auto value = std::to_string(stats.visible) + " samples, x " + limits(viewport.visible());
  value += stats.vertices ? ", y " + limits(y) : ", no finite data";
  if (selection) value += ", selection " + limits(*selection);
  if (hover) value += ", " + traces[hover->series].name + " at " +
      tick_label(hover->point.x, 0) + ": " + tick_label(hover->point.y, 0);
  if (compact && stats.vertices) value += ". Left/Right move selection, Up/Down zoom, Home reset";
  return value;
}

void Chart::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent, bool focus) {
  auto& s = *state_;
  if (!s.ready) return;
  s.brush_focused = s.compact && (focus || builder.focused_element() == s.element);
  if (!s.brush_focused) s.brush_preedit = false;
  if (!focus && builder.focused_element() != s.element) clear_keyboard_pick();
  const auto group = builder.add(parent, WidgetNode{
      .name = s.compact ? "Overview" : "Chart", .value = s.summary(), .bounds = s.bounds, .focusable = true,
      .hit_testable = true}, true, &s.element);
  if (focus) builder.request_focus(&s.element);
  builder.add(group, WidgetNode{.name = "Plot", .bounds = s.plot,
      .hit_testable = true, .cursor = CursorShape::crosshair});
  if (s.compact) return;
  for (std::size_t i = 0; i < s.traces.size(); ++i) {
    const auto& t = s.traces[i];
    WidgetNode button{.role = AccessibilityRole::button, .name = t.name,
        .value = t.enabled ? "Visible" : "Hidden", .patterns = {.invokable = true, .selected = t.enabled},
        .bounds = t.legend, .hit_testable = true, .cursor = CursorShape::pointing_hand};
    button.on_action = [weak = std::weak_ptr<State>(state_), i](const AccessibilityActionRequested& e) {
      const auto state = weak.lock();
      if (!state || !state->ready || e.kind != AccessibilityActionKind::invoke || !state->toggle(i))
        return EventResult::unhandled();
      return EventResult::consumed_event();
    };
    builder.add(group, std::move(button));
  }
}

} // namespace cgpui::charts
