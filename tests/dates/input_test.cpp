#include "../../examples/dates/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(940, 640), lab::dates::make_dates());
  auto& scene = *w.root_view_as<lab::dates::Scene>();
  auto& range = scene.range;
  auto& single = scene.single;
  w.draw_frame();
  const auto key = [&](unsigned code, bool ctrl = false, bool shift = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = ctrl}});
    w.draw_frame();
  };
  const auto input = [&](std::string s) {
    const auto ok = w.dispatch_platform_event(TextInput{.text = std::move(s)});
    w.draw_frame();
    return ok;
  };
  const auto click = [&](Rect r) {
    const Point p{r.origin.x + 12, r.origin.y + 12};
    w.dispatch_pointer_button(MouseButton::left, true, p);
    w.dispatch_pointer_button(MouseButton::left, false, p);
    w.draw_frame();
  };
  const auto calendar = w.input_state().keyboard_focus_element_owner;
  CHECK(calendar && scene.ready && !range.value() && single.draft() == "2024-02-29");
  // Tab backwards from the calendar enters the second then first date field.
  key(9, false, true);
  key(9, false, true);
  const auto start = w.input_state().keyboard_focus_element_owner;
  CHECK(start && start != calendar);
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "nian"}));
  key(13);
  CHECK(range.draft().empty() && range.error() == DateError::none);
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                .text = "2023年12月31日"}));
  key(9);
  const auto end = w.input_state().keyboard_focus_element_owner;
  CHECK(end && end != start && end != calendar);
  CHECK(input("2024年1月2日"));
  key(13);
  const DateRange new_year{{2023, 12, 31}, {2024, 1, 2}};
  CHECK(range.value() == new_year && w.input_state().keyboard_focus_element_owner == calendar);
  key(27);
  CHECK(w.input_state().keyboard_focus_element_owner == end);
  CHECK(input("2024-02-30"));
  key(13);
  CHECK(range.value() == new_year && range.draft(1) == "2024-02-30");
  CHECK(range.error() == DateError::invalid && w.input_state().keyboard_focus_element_owner == end);
  const auto frame = observer.latest(w);
  CHECK(frame && std::ranges::any_of(frame->nodes, [](const NodeSample& n) {
    return n.value.contains("有效日期");
  }));
  key(27);
  CHECK(range.draft(1) == "2024年1月2日" && range.error() == DateError::none);
  CHECK(app.write_to_clipboard("2022-12-30"));
  key('V', true);
  key(13);
  CHECK(range.error() == DateError::reversed && range.value() == new_year);
  key(27);
  key(40);
  CHECK(range.cursor() == new_year.last && w.input_state().keyboard_focus_element_owner == calendar);
  key(39);
  key(13);
  CHECK(range.anchor() == CivilDate{2024, 1, 3} && range.value() == new_year);
  key(27);
  CHECK(!range.anchor() && range.value() == new_year && w.input_state().keyboard_focus_element_owner == end);
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "pending"}));
  key(9, false, true);
  CHECK(w.input_state().keyboard_focus_element_owner == start);
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                .text = "迟到"}));
  CHECK(range.draft() == "2023年12月31日" && range.value() == new_year);
  key(115);
  CHECK(w.input_state().keyboard_focus_element_owner == calendar);
  key(27);
  CHECK(w.input_state().keyboard_focus_element_owner == start);

  click(*single.field_rect());
  key('A', true);
  CHECK(input("1900-02-29"));
  key(13);
  CHECK(single.error() == DateError::invalid && single.draft() == "1900-02-29");
  CHECK(input(std::string(129, 'x')) && single.draft() == "1900-02-29");
  CHECK(input("a\nb") && input("\xc1\x80") && single.draft() == "1900-02-29");
  key('A', true);
  CHECK(input("1899-01-01"));
  key(13);
  CHECK(single.error() == DateError::out_of_bounds);
  key('A', true);
  CHECK(input("2024-02-14"));
  key(13);
  CHECK(single.error() == DateError::disabled);
  key('A', true);
  CHECK(input("2000-02-29"));
  key(13);
  CHECK(single.value() == DateRange{{2000, 2, 29}, {2000, 2, 29}} && range.value() == new_year);
  key(34, false, true);
  CHECK(single.cursor() == CivilDate{2001, 2, 28});
  key(33);
  CHECK(single.cursor() == CivilDate{2001, 1, 28});
  key(35);
  CHECK(single.cursor() == CivilDate{2001, 2, 3});
  key(36);
  CHECK(single.cursor() == CivilDate{2001, 1, 28});
  key(46);
  CHECK(!single.value() && single.draft().empty());
  return 0;
}
