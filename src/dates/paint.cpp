#include "picker_internal.hpp"

#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace cgpui {
namespace {

Rect inset(Rect rect, float n) {
  return {{rect.origin.x + n, rect.origin.y + n}, {rect.size.width - n * 2, rect.size.height - n * 2}};
}

void centered(PaintList& list, const WorkbenchTheme& theme, Rect bounds,
              std::string_view text, Color color, float size) {
  const auto width = measure_text(text, theme.font, size, list.scale()).logical_size.width;
  const auto dx = std::max(0.0F, (bounds.size.width - width) / 2);
  list.push_clip(bounds);
  list.fill_text({{bounds.origin.x + dx, bounds.origin.y + (bounds.size.height - size - 5) / 2},
                  {width + 3, size + 6}}, color, text, theme.font, size);
  list.pop_clip();
}

} // namespace

void DatePicker::paint(PaintList& list, const WorkbenchTheme& t) const {
  const auto& s = *state_;
  if (!s.ready) return;
  const auto [x, y] = s.bounds.origin;
  const auto [w, h] = s.bounds.size;
  const auto radius = BorderRadii::all(t.corner_radius);
  list.push_clip(s.bounds);
  for (unsigned i = 0; i < s.count(); ++i) {
    const auto r = s.fields[i];
    if (s.editing == i) {
      s.editor->paint(list, t);
    } else {
      list.fill_stroked_rounded_rect(r, t.surface_alt, radius, t.border, 1);
      const auto empty = s.drafts[i].empty();
      const auto placeholder = s.count() == 1 ? s.local("YYYY-MM-DD", "年-月-日") :
          (i ? s.local("End date", "结束日期") : s.local("Start date", "开始日期"));
      list.push_clip(inset(r, 5));
      list.fill_text({{r.origin.x + 10, y + 10}, {r.size.width - 16, 20}},
                     empty ? t.text_muted : t.text, empty ? placeholder : s.drafts[i], t.font, 13);
      list.pop_clip();
    }
    if (error() != DateError::none) list.stroke_rounded_rect(r, t.dirty, radius, 2);
  }
  list.fill_text({{x + 1, y + 44}, {w - 2, 19}}, error() == DateError::none ? t.text_muted : t.text,
                 s.status(), t.font, 12);
  centered(list, t, {{x + 63, y + 70}, {w - 126, 30}}, s.caption(), t.text, 16);
  for (const auto& button : s.buttons) {
    list.fill_rounded_rect(button.bounds, t.surface_alt, radius);
    centered(list, t, button.bounds, button.label, button.enabled ? t.text : t.text_disabled, 13);
  }
  constexpr std::array english{"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
  constexpr std::array chinese{"日", "一", "二", "三", "四", "五", "六"};
  for (unsigned i = 0; i < 7; ++i) {
    const auto day = (s.week_start + i) % 7;
    centered(list, t, {{x + w * i / 7, y + 106}, {w / 7, 27}}, s.local(english[day], chinese[day]),
             t.text_muted, 12);
  }
  const auto range = anchor() ? preview() : value();
  for (const auto& [day, bounds] : s.days) {
    const bool enabled = s.selection.enabled(day);
    const bool selected = range && range->first <= day && day <= range->last;
    const bool end = (selected && (day == range->first || day == range->last)) || day == anchor();
    const auto inner = inset(bounds, 3);
    if (selected && !end) list.fill_rect({{bounds.origin.x, inner.origin.y},
                                         {bounds.size.width, inner.size.height}}, t.selection);
    if (end) list.fill_rounded_rect(inner, t.accent, radius);
    else if (day == s.hover && enabled) list.fill_rounded_rect(inner, t.hover, radius);
    if (day == s.cursor && s.focused) list.stroke_rounded_rect(inset(bounds, 1), t.accent, radius, 2);
    const auto color = !enabled ? t.text_disabled : end ? t.accent_text :
                       day.month == s.cursor.month ? t.text : t.text_muted;
    centered(list, t, inner, std::to_string(day.day), color, 13);
    const auto cx = bounds.origin.x + bounds.size.width / 2;
    const auto cy = bounds.origin.y + bounds.size.height / 2;
    if (!enabled) list.fill_rect({{cx - 9, cy}, {18, 1}}, color);
    if (day == s.today)
      list.fill_rounded_rect({{cx - 4, inner.origin.y + inner.size.height - 4}, {8, 2}},
                            end ? t.accent_text : t.accent, BorderRadii::all(1));
  }
  list.fill_rect({{x, y + h - 44}, {w, 1}}, t.divider);
  list.pop_clip();
}

} // namespace cgpui
