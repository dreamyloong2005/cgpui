#include "cgpui/testing/driver.hpp"
#include "../../examples/component_lab/progress.hpp"

#include <memory>

int main() {
  using namespace cgpui;
  using namespace cgpui::testing;
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  Driver driver(observer, window);
  const Locator slider{.key_path = {"demo/slider"}, .role = AccessibilityRole::slider};
  const Locator bar{.role = AccessibilityRole::label, .name = "Progress"};
  const KeyboardKey right{.key_code = 39};
  if (driver.wait_for_value(slider, "25%", 1) != Step::ok) return 1;
  if (driver.press(slider, right) != Step::not_focused) return 2;
  const auto initial = observer.latest(window);
  const auto target = locate(*initial, slider).unique();
  if (!target || !observer.resolve(*target)) return 3;
  const auto fill = locate(*initial, Locator{.key_path = {"demo/bar"}}).unique();
  if (!fill || !observer.resolve(*fill) || observer.resolve(*fill)->value != "25%") return 15;
  if (driver.focus(slider) != Step::ok) return 13;
  if (driver.press(slider, right) != Step::ok || observer.resolve(*target)) return 4;
  if (driver.wait_for_value(bar, "75%", 1) != Step::ok) return 5;
  const auto before = window.render_snapshot().present_count;
  if (driver.wait_for_value(bar, "1%", 3) != Step::timeout ||
      window.render_snapshot().present_count != before + 3) return 6;
  if (driver.click(slider) != Step::ok || driver.wait_for_value(bar, "50%", 1) != Step::ok) return 7;
  if (driver.click(Locator{.name = "absent"}) != Step::missing) return 8;

  window.dispatch_pointer_button(MouseButton::left, true, {150, 160});
  if (driver.refresh() != Step::ok) return 9;
  const auto drag = observer.latest(window);
  const auto handle = locate(*drag, slider).unique();
  if (!handle) return 14;
  const auto node = observer.resolve(*handle);
  if (!node || !node->focused || !node->captured || node->value != "25%") return 10;
  window.dispatch_pointer_button(MouseButton::left, false, {150, 160});
  if (driver.action(slider, {.kind = AccessibilityActionKind::invoke}) != Step::unhandled) return 16;
  if (driver.action(slider, {.kind = AccessibilityActionKind::set_range_value,
                             .element_id = 999, .numeric_value = 42}) != Step::ok ||
      driver.wait_for_value(bar, "42%", 1) != Step::ok) return 17;

  TestApp unrelated;
  auto other = unrelated.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  if (other.runtime_id() != window.runtime_id() || observer.latest(other) ||
      Driver(observer, other).click(slider) != Step::unavailable ||
      other.render_snapshot().present_count != 0) return 11;
  (void)window.dispatch_platform_event(WindowCloseRequested{});
  return driver.click(slider) == Step::closed ? 0 : 12;
}
