#include "../../examples/charts/market_scene.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(980, 740), std::make_unique<lab::charts::MarketScene>());
  auto& scene = *w.root_view_as<lab::charts::MarketScene>();
  auto& overview = scene.overview;
  auto& detail = scene.detail.viewport();
  w.dispatch_window_focus(true);
  w.simulate_resize({1960, 1480}, DpiScale{2});
  w.draw_frame();
  CHECK(scene.ready && w.input_state().keyboard_focus_element_owner);
  const auto main = *w.input_state().keyboard_focus_element_owner;
  const auto initial = overview.metrics();
  CHECK(initial.width == 1880 && initial.height == 124 && initial.uploads == 1);
  const auto press = [&](unsigned code, KeyboardModifiers mods = {}) {
    w.dispatch_keystroke({.key_code = code, .modifiers = mods});
    w.draw_frame();
  };
  const auto passes = [&](KeyboardModifiers mods = {}) {
    bool consumed = false;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = overview.handle_event(KeyboardKey{.key_code = 37, .modifiers = mods}, cx).consumed;
    });
    return !consumed;
  };
  const auto linked = [&](Range wanted) {
    return overview.selection() == wanted && detail.visible() == wanted &&
           overview.viewport().visible() == detail.domain();
  };
  const auto cached = [&](Metrics before) {
    const auto now = overview.metrics();
    return now.queries == before.queries && now.builds == before.builds &&
           now.uploads == before.uploads && now.bytes == before.bytes;
  };
  const auto ring = [&](SystemAppearanceMode mode) {
    const auto theme = workbench_theme({.mode = mode, .high_contrast = true});
    PaintList list;
    list.set_scale({2});
    overview.paint(list, theme);
    return std::ranges::any_of(list.commands(), [&](const PaintCommand& c) {
      const auto& r = c.rounded_rect;
      return c.kind == PaintCommandKind::rounded_rect && !r.fill_enabled && r.border_color &&
             r.border_color->r == theme.focus_ring.r && r.border_color->g == theme.focus_ring.g &&
             r.border_color->b == theme.focus_ring.b && r.border_width == theme.focus_ring_width;
    });
  };
  CHECK(passes() && linked({943, 1023}) && !ring(SystemAppearanceMode::light));
  press(9); // The overview must be reachable without first clicking or dragging.
  CHECK(w.input_state().keyboard_focus_element_owner && w.input_state().keyboard_focus_element_owner != main);
  const auto owner = *w.input_state().keyboard_focus_element_owner;
  const auto reports = [&](std::string_view text) {
    AccessibilityTreeSnapshot tree;
    w.window().with_context([&](const WindowRuntimeContext& cx) { tree = cx.accessibility_snapshot(); });
    const auto* node = tree.node(owner);
    return node && node->focused && node->name == "Overview" && node->value.contains(text);
  };
  CHECK(reports("Left/Right") && reports("selection 943 to 1023"));
  CHECK(ring(SystemAppearanceMode::light) && ring(SystemAppearanceMode::dark));
  CHECK(passes({.shift = true}) && passes({.control = true}) && passes({.alt = true}) && passes({.super = true}));
  w.dispatch_window_focus(false);
  CHECK(passes());
  w.dispatch_window_focus(true);
  w.focus(owner);
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.capture_pointer(main); });
  CHECK(w.input_state().pointer_captured && passes());
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.release_pointer(main); });
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "ni"}));
  w.draw_frame();
  CHECK(passes() && linked({943, 1023}));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));

  press(39); // Already at the right edge.
  CHECK(linked({943, 1023}));
  press(37);
  CHECK(linked({927, 1007}) && reports("selection 927 to 1007"));
  press(38);
  CHECK(linked({947, 987}));
  press(40);
  CHECK(linked({927, 1007}) && cached(initial));
  const auto before = scene.detail.metrics();
  scene.advance();
  w.draw_frame();
  CHECK(linked({927, 1007}) && scene.detail.metrics().queries == before.queries &&
        scene.detail.metrics().uploads == before.uploads);
  const auto extended = overview.metrics();
  press(39);
  CHECK(linked({943, 1023}));
  press(39); // Clamp without shrinking; the next append follows the new end.
  CHECK(linked({944, 1024}) && cached(extended));
  scene.advance();
  w.draw_frame();
  CHECK(linked({945, 1025}) && reports("selection 945 to 1025"));

  const auto latest = overview.metrics();
  const auto p = overview.plot();
  const auto point = [&](float x) { return Point{p.origin.x + x * p.size.width, p.origin.y + 10}; };
  w.dispatch_pointer_button(MouseButton::left, true, point(.25F));
  w.dispatch_pointer_move(point(.75F));
  w.draw_frame();
  CHECK(w.input_state().pointer_captured && passes() && linked({256.25, 768.75}));
  press(27);
  w.dispatch_pointer_button(MouseButton::left, false, point(.75F));
  CHECK(!w.input_state().pointer_captured && linked({945, 1025}));
  press(36);
  CHECK(linked({0, 1025}));
  press(38);
  CHECK(linked({256.25, 768.75}));
  press(9, {.shift = true});
  CHECK(w.input_state().keyboard_focus_element_owner == main && !ring(SystemAppearanceMode::dark) && passes());
  press(38); // Detail zoom updates the brush; it must not zoom a second time.
  CHECK(linked({384.375, 640.625}) && cached(latest));
  return 0;
}
