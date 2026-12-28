#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/live_progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using inspector::Commit;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

class Host final : public View {
 public:
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override { runtime = &cx.runtime; return {}; }
  void paint(PaintList&, Size) override {}
};

constexpr auto row = R"({"schema":1,"scene":"progress","controls":{"key":"demo/controls",
  "type":"row","children":[{"key":"demo/slider","type":"slider"},{"key":"demo/value","type":"number"}]}})";
constexpr auto column = R"({"schema":1,"scene":"progress","controls":{"key":"demo/controls",
  "type":"column","gap":12,"children":[{"key":"demo/value","type":"number"},{"key":"demo/slider","type":"slider"}]}})";
constexpr auto swapped = R"({"schema":1,"scene":"progress","controls":{"key":"demo/controls",
  "type":"row","children":[{"key":"demo/slider","type":"number"},{"key":"demo/value","type":"slider"}]}})";
constexpr auto empty = R"({"schema":1,"scene":"progress","controls":{"key":"demo/controls",
  "type":"row","children":[]}})";

void click(TestAppWindow& window, Point position) {
  window.dispatch_pointer_button(MouseButton::left, true, position);
  window.dispatch_pointer_button(MouseButton::left, false, position);
  window.draw_frame();
}

void ime(TestAppWindow& window, ImeCompositionPhase phase, const char* text) {
  (void)window.dispatch_platform_event(ImeComposition{.phase = phase, .text = text});
}

int percent(TestAppWindow& window) { return window.root_view_as<lab::Progress>()->percent(); }

void draft(TestAppWindow& window, const char* text) {
  (void)window.dispatch_platform_event(TextInput{.text = text});
}
} // namespace

int main() {
  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  FrameObserver observer(runtime);
  inspector::LiveProgress live(runtime.app_theme());
  auto a = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto b = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto placement = [&](const TestAppWindow& window) {
    return runtime.window_runtime_record(window.runtime_id())->window->state().ime_text_input_placement;
  };
  auto apply = [&](int revision, std::string_view text) {
    return live.apply(runtime, observer, {static_cast<std::uint64_t>(revision),
        devtools::parse_live_config(text, live.schema())});
  };
  a.draw_frame();
  b.draw_frame();
  const auto slider = *observer.latest(a)->nodes.at(2).element_id;
  a.dispatch_pointer_button(MouseButton::left, true, {150, 160});
  a.dispatch_pointer_move({200, 160});
  CHECK(percent(a) == 50 && a.input_state().pointer_captured);
  CHECK(apply(1, row) == Commit::applied);
  const auto pair = observer.latest(a);
  CHECK(pair->nodes.size() == 5 && pair->nodes[3].element_id == slider);
  CHECK(pair->nodes[3].focused && pair->nodes[3].captured && pair->nodes[3].parent == 2);
  const auto editor = *pair->nodes[4].element_id;
  click(b, {300, 160});
  draft(b, "4");
  ime(b, ImeCompositionPhase::update, "2");
  b.draw_frame();
  CHECK(placement(b) && placement(b)->surrounding_text == "4" && !placement(a));
  CHECK(apply(2, column) == Commit::applied);
  const auto reversed = observer.latest(b);
  CHECK(reversed->nodes[3].element_id == editor && reversed->nodes[3].focused);
  CHECK(reversed->nodes[4].element_id == slider && reversed->nodes[4].bounds->origin.y == 184);
  CHECK(placement(b) && placement(b)->rect.origin.x < 220 && observer.latest(a)->nodes[4].captured);
  CHECK(apply(3, column) == Commit::unchanged && observer.latest(b) == reversed);
  CHECK(apply(4, R"({"schema":1,"scene":"progress","controls":{}})") == Commit::rejected);
  CHECK(observer.latest(b) == reversed && a.input_state().pointer_captured);
  // An empty update may clear an active preedit immediately before its commit.
  ime(b, ImeCompositionPhase::update, "");
  ime(b, ImeCompositionPhase::commit, "2");
  b.dispatch_keystroke({.key_code = 13});
  CHECK(percent(b) == 42 && percent(a) == 50);
  a.dispatch_pointer_move({250, 196});
  CHECK(percent(a) == 75);

  click(b, {200, 160});
  draft(b, "1");
  ime(b, ImeCompositionPhase::update, "3");
  b.draw_frame();
  CHECK(placement(b));
  CHECK(apply(5, swapped) == Commit::applied);
  const auto changed = observer.latest(a);
  CHECK(!a.input_state().pointer_captured && !a.input_state().pointer_down_element_id);
  CHECK(!a.input_state().dragging && !a.input_state().dragging_element_id && !a.input_state().hovered_element_id);
  CHECK(!a.input_state().keyboard_focus_element_owner && !b.input_state().keyboard_focus_element_owner);
  CHECK(!placement(b));
  for (const auto index : {3, 4}) {
    CHECK(changed->nodes[index].element_id != editor && changed->nodes[index].element_id != slider);
  }
  a.dispatch_pointer_move({210, 160});
  a.dispatch_pointer_button(MouseButton::left, false, {210, 160});
  a.dispatch_keystroke({.key_code = 39});
  (void)a.dispatch_platform_event(AccessibilityActionRequested{.kind = AccessibilityActionKind::set_range_value,
      .element_id = slider.value, .numeric_value = 99});
  CHECK(percent(a) == 75 && !a.input_state().clicked_element_id);
  click(b, {100, 160});
  ime(b, ImeCompositionPhase::commit, "3");
  ime(b, ImeCompositionPhase::update, "");
  ime(b, ImeCompositionPhase::commit, "67");
  b.dispatch_keystroke({.key_code = 13});
  CHECK(percent(b) == 42);

  // The same numeric element id in two windows must not share a draft.
  click(a, {100, 160});
  click(b, {100, 160});
  draft(a, "56");
  draft(b, "8");
  ime(b, ImeCompositionPhase::update, "1");
  b.draw_frame();
  CHECK(placement(b) && placement(b)->surrounding_text == "8");
  b.dispatch_keystroke({.key_code = 9});
  CHECK(!placement(b));
  b.dispatch_keystroke({.key_code = 9});
  ime(b, ImeCompositionPhase::commit, "1");
  b.dispatch_keystroke({.key_code = 13});
  a.dispatch_keystroke({.key_code = 13});
  CHECK(percent(a) == 56 && percent(b) == 42);
  CHECK(apply(6, empty) == Commit::applied && observer.latest(b)->nodes.size() == 3);
  CHECK(!placement(b) && !b.input_state().keyboard_focus_element_owner);
  CHECK(apply(7, row) == Commit::applied);
  CHECK(observer.latest(a)->nodes.at(3).element_id != slider);
  CHECK(!a.input_state().keyboard_focus_element_owner && percent(a) == 56);
  // A suspended surface cannot retire input by drawing another frame.
  click(b, {300, 160});
  draft(b, "9");
  ime(b, ImeCompositionPhase::update, "2");
  b.draw_frame();
  const auto retired = b.input_state().keyboard_focus_element_owner;
  CHECK(retired && placement(b));
  a.dispatch_pointer_button(MouseButton::left, true, {164, 160});
  CHECK(a.input_state().pointer_captured);
  a.simulate_resize({0, 0}, {1});
  b.simulate_resize({0, 0}, {1});
  CHECK(apply(8, empty) == Commit::applied);
  CHECK(!a.input_state().pointer_captured && !a.input_state().pointer_down_element_id);
  CHECK(!placement(b) && !b.input_state().keyboard_focus_element_owner);
  CHECK(apply(9, row) == Commit::applied);
  b.simulate_resize({400, 240}, {1});
  b.draw_frame();
  CHECK(observer.latest(b)->nodes.at(4).element_id != retired);
  click(b, {300, 160});
  ime(b, ImeCompositionPhase::commit, "2");
  b.dispatch_keystroke({.key_code = 13});
  CHECK(percent(b) == 42);
  return 0;
}
