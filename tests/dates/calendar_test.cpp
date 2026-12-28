#include "../../examples/dates/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(940, 640), lab::dates::make_dates());
  w.draw_frame();
  auto& picker = w.root_view_as<lab::dates::Scene>()->range;
  const auto at = [&](CivilDate d) {
    auto rect = picker.day_rect(d).value();
    return Point{rect.origin.x + 10, rect.origin.y + 10};
  };
  const auto click = [&](Point p) {
    w.dispatch_pointer_button(MouseButton::left, true, p);
    w.dispatch_pointer_button(MouseButton::left, false, p);
    w.draw_frame();
  };
  const auto node = [&](std::string_view prefix) {
    auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name.starts_with(prefix)) return item;
    return NodeSample{};
  };
  const auto invoke = [&](const NodeSample& n) {
    const auto result = w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = n.element_id.value().value});
    w.draw_frame();
    return result;
  };
  constexpr CivilDate today{2024, 2, 28}, leap{2024, 2, 29}, disabled{2024, 3, 3};
  CHECK(node("2024年2月28日，今天").enabled);
  CHECK(!node("2024年3月3日，不可选").enabled);
  click(at(leap));
  CHECK(picker.anchor() == leap && !picker.value());
  w.dispatch_pointer_move(at(today));
  CHECK(picker.preview() == DateRange{today, leap});
  w.dispatch_pointer_move(at({2024, 3, 4}));
  CHECK(!picker.preview());
  click(at({2024, 3, 4}));
  CHECK(picker.error() == DateError::crosses_disabled && picker.anchor() == leap);
  click(at(disabled));
  CHECK(picker.error() == DateError::disabled && !picker.value());
  click(at(today));
  CHECK(picker.value() == DateRange{today, leap} && !picker.anchor() && !picker.preview());
  CHECK(node("2024年2月29日，已选").element_id);
  const auto start_field = picker.field_rect().value();
  click({start_field.origin.x + 10, start_field.origin.y + 10});
  CHECK(w.dispatch_platform_event(TextInput{.text = "uncommitted"}));
  CHECK(invoke(node("最近七天")));
  CHECK(picker.value() == DateRange{{2024, 2, 22}, today});
  CHECK(picker.draft(0) == "2024年2月22日");
  CHECK(invoke(node("清空")) && !picker.value());
  CHECK(invoke(node("2024年2月29日")) && picker.anchor() == leap);
  CHECK(invoke(node("2024年3月1日")) && picker.value() == DateRange{leap, {2024, 3, 1}});
  CHECK(invoke(node("下一年")) && picker.cursor() == CivilDate{2025, 3, 1});
  const auto previous = node("上个月").bounds.value();
  click({previous.origin.x + 8, previous.origin.y + 8});
  CHECK(picker.cursor() == CivilDate{2025, 2, 1});
  w.simulate_resize({1000, 1200}, DpiScale{2});
  w.draw_frame();
  CHECK(picker.field_rect() && !w.root_view_as<lab::dates::Scene>()->single.field_rect());
  click(at({2025, 2, 1}));
  click(at({2025, 2, 7}));
  CHECK(picker.value() == DateRange{{2025, 2, 1}, {2025, 2, 7}});
  return 0;
}
