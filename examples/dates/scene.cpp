#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>

namespace lab::dates {
using namespace cgpui;

std::unique_ptr<Scene> make_dates() { return std::make_unique<Scene>(); }

Scene::Scene()
    : single({.today = {2024, 2, 28}, .week_start = 0,
              .rules = {{1900, 1, 1}, {2099, 12, 31}, {{2024, 2, 14}}},
              .initial = DateRange{{2024, 2, 29}, {2024, 2, 29}}}),
      range({.today = {2024, 2, 28}, .mode = DateMode::range, .locale = DateLocale::chinese,
             .week_start = 1, .rules = {{1900, 1, 1}, {2099, 12, 31}, {{2024, 3, 3}},
                                        DisabledPolicy::reject_crossing}}) {}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  const bool wide = w >= 750;
  const auto width = std::min(410.0F, wide ? (w - 140) / 2 : w - 72);
  const auto height = std::min(458.0F, h - 176);
  const auto x = (w - (wide ? 2 * width + 64 : width)) / 2;
  const auto y = (h - height) / 2 + 24;
  left_ = {{x, y}, {width, height}};
  right_ = {{wide ? x + width + 64 : x, y}, {width, height}};
  show_single_ = single.layout(wide ? left_ : Rect{});
  ready = range.layout(right_);
  WidgetTreeBuilder builder(cx);
  // Put the range first to keep its element ids when the window narrows.
  range.append_elements(builder, builder.root(), first_);
  single.append_elements(builder, builder.root());
  builder.install(cx);
  range.sync_focus(cx);
  single.sync_focus(cx);
  first_ = !ready;
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface_alt);
  if (!ready) {
    list.fill_text({{18, 18}, {350, 32}}, t.text, "Resize to at least 372 × 556", t.font, 14);
    return;
  }
  const auto left = show_single_ ? left_.origin.x : right_.origin.x;
  list.fill_text({{left - 16, left_.origin.y - 106}, {290, 32}}, t.text, "Date selection", t.font, 21);
  if (show_single_) list.fill_text({{right_.origin.x + right_.size.width - 211, left_.origin.y - 99},
      {236, 23}}, t.text_muted, "Reference date    28 Feb 2024", t.font, 13);
  const auto card = [&](const DatePicker& picker, Rect area, std::string_view title) {
    const auto [x, y] = area.origin;
    const Rect face{{x - 20, y - 53}, {area.size.width + 40, area.size.height + 73}};
    list.fill_stroked_rounded_rect(face, t.surface, BorderRadii::all(14), t.border, 1);
    list.fill_rounded_rect({{x, y - 32}, {4, 16}}, t.accent, BorderRadii::all(2));
    list.fill_text({{x + 13, y - 35}, {area.size.width - 13, 26}}, t.text, title, t.font, 15);
    picker.paint(list, t);
  };
  if (show_single_) card(single, left_, "Single date");
  card(range, right_, "日期区间");
  const auto hint = show_single_ ?
      "Tab   Fields / calendar       Arrows   Move       PgUp / PgDn   Month       Shift + PgUp / PgDn   Year       Enter   Select       Esc   Cancel" :
      "Tab 切换    方向键移动    回车选择    Esc 取消";
  list.fill_text({{left - 16, left_.origin.y + left_.size.height + 34},
                  {size.width - 28, 25}}, t.text_muted, hint, t.font, 12);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  const auto a = range.handle_event(event, cx);
  const auto b = single.handle_event(event, cx);
  return a.consumed ? a : b;
}

} // namespace lab::dates
