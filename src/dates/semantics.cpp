#include "picker_internal.hpp"

#include <utility>

namespace cgpui {

void DatePicker::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                                 bool focus_calendar) {
  auto& s = *state_;
  if (!s.ready) return;
  const auto group = builder.add(parent, WidgetNode{
      .name = s.count() == 2 ? s.local("Date range", "日期区间") : s.local("Date", "日期"),
      .value = s.status(), .bounds = s.bounds}, true);
  for (unsigned i = 0; i < s.count(); ++i) {
    const auto title = s.count() == 1 ? s.local("Date", "日期") :
        (i ? s.local("End date", "结束日期") : s.local("Start date", "开始日期"));
    builder.add(group, WidgetNode{.role = AccessibilityRole::text_input, .name = title,
        .value = draft(i), .bounds = s.fields[i], .focusable = true,
        .hit_testable = true, .cursor = CursorShape::text}, true, &s.ids[i]);
  }
  const auto [x, y] = s.bounds.origin;
  const auto [w, h] = s.bounds.size;
  const auto calendar = builder.add(group, WidgetNode{
      .name = s.caption(), .value = format_date(s.cursor, s.locale),
      .bounds = {{x, y + 68}, {w, h - 68}}, .focusable = true, .hit_testable = true},
      true, &s.calendar);
  if (std::exchange(s.request_calendar, false) || focus_calendar) builder.request_focus(&s.calendar);

  const auto action = [weak = std::weak_ptr<State>(state_)](auto change) {
    return [weak, change](const AccessibilityActionRequested& event) {
      auto state = weak.lock();
      if (!state || !state->ready || event.kind != AccessibilityActionKind::invoke)
        return EventResult::unhandled();
      change(*state);
      state->request_calendar = true;
      return EventResult::consumed_event();
    };
  };
  for (const auto& button : s.buttons) {
    WidgetNode node{.role = AccessibilityRole::button, .name = button.name,
        .patterns = {.invokable = button.enabled}, .bounds = button.bounds,
        .hit_testable = button.enabled, .enabled = button.enabled};
    if (button.enabled) {
      node.cursor = CursorShape::pointing_hand;
      node.on_action = action([a = button.action](State& target) { target.invoke(a); });
    }
    builder.add(calendar, std::move(node));
  }
  const auto value = s.selection.value();
  for (const auto& [day, bounds] : s.days) {
    const bool selected = value && value->first <= day && day <= value->last;
    const bool enabled = s.selection.enabled(day);
    auto name = format_date(day, s.locale);
    if (day == s.today) name += s.local(", today", "，今天");
    if (!enabled) name += s.local(", unavailable", "，不可选");
    if (selected) name += s.local(", selected", "，已选");
    if (day == s.selection.anchor()) name += s.local(", start", "，起点");
    WidgetNode node{.role = AccessibilityRole::button, .name = std::move(name),
        .patterns = {.invokable = enabled, .selected = selected}, .bounds = bounds,
        .hit_testable = enabled, .enabled = enabled};
    if (enabled) {
      node.cursor = CursorShape::pointing_hand;
      node.on_action = action([day](State& target) { target.choose(day); });
    }
    builder.add(calendar, std::move(node));
  }
}

} // namespace cgpui
