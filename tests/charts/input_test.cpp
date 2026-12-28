#include "../../examples/charts/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1160, 660), lab::charts::make_charts());
  auto& scene = *w.root_view_as<lab::charts::Scene>();
  auto& chart = scene.chart;
  w.draw_frame();
  const auto initial = chart.metrics();
  CHECK(scene.ready && initial.visible == 1'000'000 && initial.width == 1024);
  CHECK(initial.inspected < 100'000 && initial.vertices <= 4 * 1025 && initial.uploads == 1);
  auto& viewport = chart.viewport();
  const auto domain = viewport.domain();
  const auto plot = chart.plot();
  const auto at = [&](float fraction) {
    return Point{plot.origin.x + fraction * plot.size.width, plot.origin.y + plot.size.height / 2};
  };
  const auto key = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code});
    w.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  CHECK(observer.latest(w)->nodes.size() < 10 && node("Chart").focusable);
  const auto reduced = scene.signal.geometry(domain.low, domain.high, 1024);
  constexpr std::size_t raw = 333333;
  CHECK(std::ranges::find(reduced.vertices, raw, &Vertex::index) == reduced.vertices.end());
  w.dispatch_pointer_move(at(1.0F / 3));
  w.draw_frame();
  CHECK(chart.hover() && chart.hover()->index == raw && chart.hover()->point == scene.signal.at(raw));
  CHECK(node("Chart").value.contains("333333") && chart.metrics().uploads == initial.uploads);
  w.dispatch_pointer_move(at(0.57F));
  w.draw_frame();
  CHECK(!chart.hover() && chart.metrics().queries == initial.queries);
  CHECK(w.dispatch_platform_event(PointerScrolled{.delta = {0, 3}, .position = at(0.25F)}));
  w.draw_frame();
  const auto zoom = viewport.visible();
  CHECK(std::abs(Scale(zoom).value(0.25) - Scale(domain).value(0.25)) < 0.01);
  CHECK(zoom.low < 250000 && zoom.high > 250000 && chart.y_range().high >= 8);
  w.dispatch_pointer_button(MouseButton::left, true, at(0.75F));
  w.dispatch_pointer_move(at(0.50F));
  w.draw_frame();
  CHECK(w.input_state().pointer_captured && viewport.visible().low > zoom.low);
  key(27);
  CHECK(!w.input_state().pointer_captured && viewport.visible() == zoom);
  w.dispatch_pointer_button(MouseButton::left, true, at(0.5F));
  w.dispatch_pointer_button(MouseButton::left, false, at(0.25F));
  w.draw_frame();
  CHECK(!w.input_state().pointer_captured && viewport.visible().low > zoom.low);
  const auto before = chart.metrics();
  key(32);
  CHECK(scene.signal.size() == 1'004'096 && chart.metrics().queries == before.queries);
  CHECK(chart.metrics().uploads == before.uploads);
  key(36);
  CHECK(viewport.visible() == viewport.domain() && chart.metrics().visible == scene.signal.size());
  const auto ref = node("Reference");
  CHECK(ref.bounds && ref.element_id && !chart.enabled(1));
  CHECK(w.dispatch_platform_event(AccessibilityActionRequested{.kind = AccessibilityActionKind::invoke,
      .element_id = ref.element_id->value}));
  w.draw_frame();
  CHECK(chart.enabled(1) && chart.metrics().visible == scene.signal.size() + scene.reference.size());
  const auto legend = ref.bounds->origin;
  w.dispatch_pointer_button(MouseButton::left, true, {legend.x + 5, legend.y + 5});
  w.dispatch_pointer_button(MouseButton::left, false, {legend.x + 5, legend.y + 5});
  w.draw_frame();
  CHECK(!chart.enabled(1));
  key('1');
  CHECK(!chart.metrics().visible);
  key('1');
  for (unsigned code : {'A', 'B', 'S', 'L'}) {
    const auto uploads = chart.metrics().uploads;
    key(code);
    CHECK(chart.metrics().uploads == uploads + 1);
  }
  return 0;
}
