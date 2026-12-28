#include "../button_scene.hpp"
#include "cgpui/ui/test_app.hpp"

#include <memory>

int main() {
  using namespace cgpui;
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::ButtonScene>());
  window.draw_frame();
  const auto& scene = *window.root_view_as<lab::ButtonScene>();
  if (scene.active()) return 1;
  for (bool expected : {true, false}) {
    window.dispatch_pointer_button(MouseButton::left, true, {20, 20});
    window.dispatch_pointer_button(MouseButton::left, false, {20, 20});
    window.draw_frame();
    if (scene.active() != expected) return 2;
  }
  return 0;
}
