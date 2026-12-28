#include "../../examples/charts/scene.hpp"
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
  auto w = app.open_window(WindowOptions{}.size(1160, 660), lab::charts::make_charts());
  auto& scene = *w.root_view_as<lab::charts::Scene>();
  auto& chart = scene.chart;
  auto& view = chart.viewport();
  w.dispatch_window_focus(true);
  w.draw_frame();
  CHECK(scene.ready && w.input_state().keyboard_focus_element_owner);
  const auto owner = *w.input_state().keyboard_focus_element_owner;
  const auto domain = view.domain();
  const auto initial = chart.metrics();
  CHECK(initial.visible == 1'000'000 && initial.width == 1024 && initial.uploads == 1);

  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    w.dispatch_keystroke({.key_code = code, .modifiers = mods});
    w.draw_frame();
  };
  const auto step = [&](unsigned code) { key(code, {.shift = true}); };
  const auto passes = [&](KeyboardModifiers mods) {
    bool consumed = false;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = chart.handle_event(KeyboardKey{.key_code = 39, .modifiers = mods}, cx).consumed;
    });
    return !consumed;
  };
  const auto point = [&](double x) {
    const auto plot = chart.plot();
    const auto u = static_cast<float>(Scale(view.visible()).unit(x));
    w.dispatch_pointer_move({plot.origin.x + plot.size.width * u, plot.origin.y + plot.size.height / 2});
    w.draw_frame();
  };
  const auto picked = [&](std::size_t index, std::size_t series = 0) {
    const auto hit = chart.hover();
    const auto& source = series ? scene.reference : scene.signal;
    return hit && hit->series == series && hit->index == index && hit->point == source.at(index);
  };
  const auto reports = [&](std::string_view text) {
    AccessibilityTreeSnapshot tree;
    w.window().with_context([&](const WindowRuntimeContext& cx) { tree = cx.accessibility_snapshot(); });
    const auto* node = tree.node(owner);
    return node && node->focused && node->name == "Chart" && node->value.contains(text);
  };
  const auto cached = [&](Metrics before) {
    const auto m = chart.metrics();
    return m.queries == before.queries && m.builds == before.builds &&
           m.uploads == before.uploads && m.bytes == before.bytes;
  };
  CHECK(!chart.hover() && reports("1000000 samples"));
  w.release_focus(owner);
  CHECK(passes({.shift = true}));
  w.focus(owner);
  CHECK(passes({.shift = true, .control = true}) && passes({.shift = true, .alt = true}) &&
        passes({.shift = true, .super = true}));
  CHECK(!chart.hover() && view.visible() == domain);
  step(39);
  CHECK(picked(0));
  step(37);
  CHECK(picked(0));
  key(27);
  CHECK(!chart.hover());
  step(37);
  CHECK(picked(999'999));
  step(39);
  CHECK(picked(999'999));

  // The pointer takes over, then one keyboard step reaches an omitted sample.
  const auto reduced = scene.signal.geometry(domain.low, domain.high, initial.width);
  constexpr std::size_t raw = 333333;
  CHECK(std::ranges::find(reduced.vertices, raw, &Vertex::index) == reduced.vertices.end());
  point(raw - 1);
  CHECK(picked(raw - 1));
  step(39);
  CHECK(picked(raw) && reports("Signal") && reports("333333"));
  step(40);
  CHECK(picked(raw) && !chart.enabled(1));
  point(549'999);
  CHECK(picked(549'999));
  step(39);
  CHECK(picked(590'000));
  step(37);
  CHECK(picked(549'999) && view.visible() == domain && cached(initial));

  key('2');
  CHECK(chart.enabled(1));
  const auto both = chart.metrics();
  point(scene.reference.at(73).x); // Inside the signal's 40,000-sample gap.
  CHECK(picked(73, 1));
  step(38);
  CHECK(picked(590'000));
  step(38); // Wrap to the nearest sparse anchor, not the same index.
  const auto anchor = scene.reference.nearest(590'000);
  CHECK(anchor && picked(*anchor, 1) && reports("Reference"));
  step(40);
  CHECK(picked(static_cast<std::size_t>(scene.reference.at(*anchor).x)) && cached(both));
  key('2');
  key(27);
  CHECK(!chart.hover() && !chart.enabled(1));

  // The line has interpolated vertices at both edges; neither is a sample.
  CHECK(view.show({120.5, 123.5}));
  w.draw_frame();
  const auto clipped = chart.metrics();
  step(39);
  CHECK(picked(121));
  step(37);
  CHECK(picked(121));
  key(27);
  step(37);
  CHECK(picked(123));
  step(39);
  CHECK(picked(123) && cached(clipped));
  key(27);
  CHECK(view.show({120.1, 120.9}));
  w.draw_frame();
  step(39);
  step(37);
  CHECK(!chart.hover());

  key(36);
  key(38);
  const auto zoom = view.visible();
  CHECK(zoom.low > domain.low && zoom.high < domain.high);
  key(39);
  CHECK(view.visible().low > zoom.low);
  step(39);
  CHECK(chart.hover());
  w.dispatch_window_focus(false);
  w.draw_frame();
  CHECK(!chart.hover());
  return 0;
}
