#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
struct TabView final : View {
  ElementId natural, later, skipped, disabled, early;
  std::optional<ElementId> delivered;

  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder builder(cx);
    for (auto* id : {&natural, &later, &skipped, &disabled, &early})
      builder.add(builder.root(), WidgetNode{.bounds = {{}, {80, 30}}, .focusable = true,
                  .enabled = id != &disabled}, true, id);
    auto tree = builder.finish();
    tree->get(early)->set_focus_metadata({.tab_index = 1});
    tree->get(later)->set_focus_metadata({.tab_index = 2});
    tree->get(skipped)->set_focus_metadata({.tab_index = -1});
    cx.set_element_tree(std::move(tree));
    return {};
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    if (std::holds_alternative<KeyboardKey>(event))
      delivered = cx.current_event_route()->target_element_id;
    return EventResult::unhandled();
  }
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  auto one = app.open_window(WindowOptions{}.size(240, 120), std::make_unique<TabView>());
  auto two = app.open_window(WindowOptions{}.size(240, 120), std::make_unique<TabView>());
  one.draw_frame();
  two.draw_frame();
  auto& view = *one.root_view_as<TabView>();
  const auto tab = [&](ElementId id, bool reverse = false) {
    one.dispatch_keystroke({.key_code = 9, .modifiers = {.shift = reverse}});
    return one.input_state().keyboard_focus_element_owner == id && view.delivered == id;
  };
  CHECK(tab(view.early) && tab(view.later) && tab(view.natural) && tab(view.early));
  CHECK(tab(view.natural, true) && tab(view.later, true));
  one.dispatch_keystroke({.key_code = 9, .action = KeyAction::released});
  one.dispatch_keystroke({.key_code = 9, .modifiers = {.control = true}});
  CHECK(one.input_state().keyboard_focus_element_owner == view.later);
  CHECK(!two.input_state().keyboard_focus_element_owner);
  two.dispatch_keystroke({.key_code = 9, .modifiers = {.shift = true}});
  CHECK(two.input_state().keyboard_focus_element_owner == two.root_view_as<TabView>()->natural);
  CHECK(one.input_state().keyboard_focus_element_owner == view.later);
  return 0;
}
