#include "../progress.hpp"
#include "cgpui/ui/test_app.hpp"

#include <limits>
#include <memory>

namespace {
bool has_fill(lab::Progress& view, float width) {
  cgpui::PaintList list;
  view.paint(list, {400, 240});
  bool has_track = false;
  for (const auto& command : list.commands()) {
    if (command.kind != cgpui::PaintCommandKind::solid_rect) continue;
    const auto& fill = command.solid_rect;
    if (fill.rect.origin.x != 150 || fill.rect.origin.y != 96 ||
        fill.rect.size.height != 20 || fill.color.a != 1) continue;
    if (fill.rect.size.width == 100 && fill.color.r == 0 &&
        fill.color.g == 0 && fill.color.b == 1) has_track = true;
    if (has_track && fill.rect.size.width == width &&
        fill.color.r == 0 && fill.color.g == 1 && fill.color.b == 0) return true;
  }
  return false;
}
} // namespace

int main() {
  using namespace cgpui;
  TestApp app;
  auto first = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto other = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  first.draw_frame();
  other.draw_frame();
  auto& scene = *first.root_view_as<lab::Progress>();
  if (scene.percent() != 25 || !has_fill(scene, 25)) return 1;
  first.dispatch_pointer_button(MouseButton::left, true, {150, 160});
  first.dispatch_pointer_button(MouseButton::left, false, {150, 160});
  first.draw_frame();
  auto focus = first.input_state().keyboard_focus_element_owner;
  if (!focus || scene.percent() != 25) return 2;
  first.dispatch_keystroke(KeyboardKey{.key_code = 39});
  first.draw_frame();
  if (scene.percent() != 75 || !has_fill(scene, 75)) return 3;
  if (first.input_state().keyboard_focus_element_owner != focus ||
      other.root_view_as<lab::Progress>()->percent() != 25) return 4;
  first.dispatch_pointer_button(MouseButton::left, true, {200, 160});
  first.dispatch_pointer_move({350, 160});
  if (scene.percent() != 100) return 5;
  first.dispatch_pointer_button(MouseButton::left, false, {350, 160});
  first.dispatch_pointer_move({100, 160});
  if (scene.percent() != 100 || first.input_state().pointer_captured) return 6;
  first.simulate_resize({800, 480}, DpiScale{2});
  first.draw_frame();
  first.dispatch_pointer_button(MouseButton::left, true, {100, 160});
  first.dispatch_pointer_button(MouseButton::left, false, {100, 160});
  if (scene.percent() != 0) return 7;
  first.dispatch_pointer_button(MouseButton::left, true, {200, 160});
  (void)first.dispatch_platform_event(PointerCaptureChanged{.captured = false});
  first.dispatch_pointer_move({280, 160});
  if (scene.percent() != 50 || first.input_state().pointer_captured) return 8;
  first.dispatch_pointer_button(MouseButton::left, false, {280, 160});
  first.draw_frame();
  auto set_value = [&](double value) {
    (void)first.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::set_range_value,
        .element_id = focus->value, .numeric_value = value});
    first.draw_frame();
  };
  set_value(61.75);
  if (scene.percent() != 62 || !has_fill(scene, 62)) return 9;
  set_value(std::numeric_limits<double>::quiet_NaN());
  if (scene.percent() != 62) return 10;
  set_value(130);
  if (scene.percent() != 100) return 11;
  first.dispatch_keystroke(KeyboardKey{.key_code = 36});
  if (scene.percent() != 0) return 12;
  first.dispatch_keystroke(KeyboardKey{.key_code = 35});
  if (scene.percent() != 100) return 13;
  return 0;
}
