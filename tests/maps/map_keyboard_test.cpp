#include "../../examples/maps_scene/scene.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(740, 480), std::make_unique<lab::maps::Scene>());
  w.dispatch_window_focus(true);
  w.draw_frame();
  auto& scene = *w.root_view_as<lab::maps::Scene>();
  auto& map = scene.map;
  auto& camera = map.camera();
  CHECK(scene.ready && w.input_state().keyboard_focus_element_owner);
  const auto owner = *w.input_state().keyboard_focus_element_owner;
  const auto tree = [&] {
    AccessibilityTreeSnapshot snapshot;
    w.window().with_context([&](const WindowRuntimeContext& cx) { snapshot = cx.accessibility_snapshot(); });
    return snapshot;
  };
  const auto reports = [&](std::string_view text) {
    const auto snapshot = tree();
    const auto* root = snapshot.node(owner);
    return root && root->focused && root->name == "Map" && root->value.contains(text);
  };
  const auto press = [&](unsigned code = 'N', bool reverse = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = reverse}});
    w.draw_frame();
  };
  const auto passes = [&](KeyboardModifiers mods = {}, bool repeated = false, unsigned code = 'N') {
    bool consumed = false;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = map.handle_event(KeyboardKey{.key_code = code, .modifiers = mods, .repeated = repeated}, cx).consumed;
    });
    return !consumed;
  };
  CHECK(reports("Visible features: 5") && reports("N next, Shift+N previous"));
  w.release_focus(owner);
  CHECK(passes());
  w.focus(owner);
  w.dispatch_window_focus(false);
  CHECK(passes());
  w.dispatch_window_focus(true);
  CHECK(passes({.alt = true}) && passes({.control = true}) && passes({.super = true}) && passes({}, true));
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "ni"}));
  w.draw_frame();
  CHECK(passes() && !map.selected());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.capture_pointer(owner); });
  CHECK(w.input_state().pointer_captured && passes());
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.release_pointer(owner); });
  const auto center = camera.center();
  press('N', true);
  CHECK(map.selected() == 5 && reports("Marker #5: Amber Bay, 5 of 5"));
  press();
  CHECK(map.selected() == 1 && reports("Region #1: Marine reserve, 1 of 5"));
  press();
  CHECK(map.selected() == 2 && reports("Line #2: Strait crossing, 2 of 5"));
  const auto beacon = camera.project({179.5, 10});
  w.dispatch_pointer_button(MouseButton::left, true, beacon);
  CHECK(w.input_state().pointer_captured && passes() && map.selected() == 2);
  w.dispatch_pointer_button(MouseButton::left, false, beacon);
  CHECK(map.selected() == 4);
  press('N', true);
  CHECK(map.selected() == 3 && reports("Marker #3: Port Fern, 3 of 5"));
  // Holding Esc to cancel a pan must not also clear the selection.
  w.dispatch_pointer_button(MouseButton::left, true, beacon);
  w.dispatch_pointer_move({beacon.x - 30, beacon.y});
  CHECK(w.input_state().pointer_captured && camera.center() != center);
  press(27);
  CHECK(!w.input_state().pointer_captured && camera.center() == center && map.selected() == 3);
  w.dispatch_pointer_button(MouseButton::left, false, beacon);
  CHECK(passes({}, true, 27) && passes({.shift = true}, false, 27) && map.selected() == 3);
  w.dispatch_window_focus(false);
  CHECK(passes({}, false, 27) && map.selected() == 3);
  w.dispatch_window_focus(true);
  press(27);
  CHECK(!map.selected() && !reports("Esc clear") && camera.center() == center && camera.zoom() == 3);
  CHECK(passes({}, false, 27));

  // Same name, same point, multiple world copies. Hidden labels and an
  // unnamed marker must still be reachable once per distinct business ID.
  map.clear_features();
  constexpr Color coral{1, 0.23F, 0.14F};
  CHECK(map.add({501, maps::Shape::marker, "Twin", {{0, 0}}, coral}));
  CHECK(map.add({22, maps::Shape::marker, "Twin", {{0, 0}}, coral}));
  CHECK(map.add({49, maps::Shape::marker, "", {{90, 0}}, coral}));
  CHECK(camera.set({0, 0}, 0));
  w.draw_frame();
  CHECK(reports("Visible features: 3"));
  press();
  CHECK(map.selected() == 501 && reports("Marker #501: Twin, 1 of 3"));
  const auto copies = tree();
  CHECK(std::ranges::count_if(copies.nodes, [](const auto& node) {
    return node.name == "Twin" && node.value == "Marker #501" && node.patterns.selected == true;
  }) == 3);
  PaintList paint;
  map.paint(paint, {});
  CHECK(std::ranges::count_if(paint.commands(), [](const PaintCommand& cmd) {
    return cmd.kind == PaintCommandKind::rounded_rect && !cmd.rounded_rect.fill_enabled;
  }) == 3);
  CHECK(std::ranges::any_of(paint.commands(), [](const PaintCommand& cmd) {
    return cmd.kind == PaintCommandKind::text && cmd.text.content == "Marker #501: Twin";
  }));
  press();
  CHECK(map.selected() == 22 && reports("Marker #22: Twin, 2 of 3"));
  press('N', true);
  CHECK(map.selected() == 501);
  const auto unnamed = std::ranges::find(copies.nodes, "Marker #49", &AccessibilityNode::name);
  CHECK(unnamed != copies.nodes.end() && w.dispatch_platform_event(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = unnamed->element_id.value}));
  CHECK(map.selected() == 49);
  press();
  CHECK(map.selected() == 501);

  CHECK(camera.set({-90, 0}, 4));
  w.draw_frame();
  CHECK(reports("Selected #501 offscreen") && reports("Visible features: 0") && !reports("N next"));
  CHECK(passes() && map.selected() == 501 && !reports("Twin"));
  CHECK(camera.set({90, 0}, 4));
  w.draw_frame();
  press('N', true);
  CHECK(map.selected() == 49 && reports("Marker #49, 1 of 1"));
  press();
  CHECK(map.selected() == 49);
  map.clear_features();
  w.draw_frame();
  CHECK(!map.selected() && passes() && !reports("offscreen") && !reports("N next"));
  return 0;
}
