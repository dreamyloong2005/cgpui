#include "picker_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui {
using namespace dates_detail;

bool DatePicker::layout(Rect bounds) {
  auto& s = *state_;
  if (s.ready && s.bounds.origin.x == bounds.origin.x && s.bounds.origin.y == bounds.origin.y &&
      s.bounds.size.width == bounds.size.width && s.bounds.size.height == bounds.size.height)
    return true;
  s.ready = std::isfinite(bounds.origin.x + bounds.size.width) &&
            std::isfinite(bounds.origin.y + bounds.size.height) &&
            bounds.size.width >= 300 && bounds.size.height >= 380;
  s.bounds = bounds;
  if (s.ready) s.populate();
  else {
    s.buttons.clear();
    s.days.clear();
    s.hover.reset();
  }
  return s.ready;
}

void DatePicker::State::populate() {
  const auto [x, y] = bounds.origin;
  const auto [w, h] = bounds.size;
  const auto width = (w - 10 * (count() - 1)) / count();
  for (unsigned i = 0; i < count(); ++i)
    fields[i] = {{x + i * (width + 10), y}, {width, 38}};

  days.clear();
  const CivilDate first{cursor.year, cursor.month, 1};
  const int offset = static_cast<int>((weekday(first) + 7 - week_start) % 7);
  const auto dy = (h - 190) / 6;
  for (int i = 0; i < 42; ++i) {
    auto d = shift_days(first, i - offset);
    if (d) days.push_back({*d, {{x + (i % 7) * (w / 7), y + 138 + (i / 7) * dy}, {w / 7, dy}}});
  }

  buttons.clear();
  const auto nav = [&](Action action, float px, std::string text, std::string name, int delta) {
    const auto to = shift_months(cursor, delta);
    const auto edge = delta < 0 ? minimum : maximum;
    const bool enabled = to && ((delta < 0 ? *to >= edge : *to <= edge) ||
        (to->year == edge.year && to->month == edge.month));
    buttons.push_back({action, {{px, y + 70}, {29, 30}}, std::move(text), std::move(name), enabled});
  };
  nav(Action::back_year, x, "<<", local("Previous year", "上一年"), -12);
  nav(Action::back_month, x + 32, "<", local("Previous month", "上个月"), -1);
  nav(Action::next_month, x + w - 61, ">", local("Next month", "下个月"), 1);
  nav(Action::next_year, x + w - 29, ">>", local("Next year", "下一年"), 12);
  const auto shortcut = [&](Action action, float px, std::string label, bool enabled) {
    buttons.push_back({action, {{px, y + h - 34}, {w / 3 - 6, 32}}, label, label, enabled});
  };
  shortcut(Action::today, x, local("Today", "今天"), selection.enabled(today));
  const auto start = shift_days(today, -6);
  if (count() == 2) shortcut(Action::last_week, x + w / 3 + 3, local("Last 7 days", "最近七天"),
                            start && selection.validate({*start, today}) == DateError::none);
  shortcut(Action::clear, x + 2 * w / 3 + 6, local("Clear", "清空"), true);
}

std::optional<Rect> DatePicker::day_rect(CivilDate day) const {
  for (const auto& item : state_->days) if (item.date == day) return item.bounds;
  return {};
}

std::optional<Rect> DatePicker::field_rect(unsigned index) const {
  if (!state_->ready || index >= state_->count()) return {};
  return state_->fields[index];
}

std::optional<CivilDate> DatePicker::State::hit_day(Point p) const {
  for (const auto& item : days) if (contains(item.bounds, p)) return item.date;
  return {};
}

} // namespace cgpui
