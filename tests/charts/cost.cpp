// CPU redraw probe only. No chart commands go to a renderer; the TestApp
// host supplies a real window context solely for injected pointer events.
#include "../../examples/charts/scene.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cost_checks.hpp"
#include "cost_report.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <string_view>

namespace charts_cost {
namespace {
using namespace cgpui;
using namespace cgpui::charts;

struct PointerHost final : View {
  explicit PointerHost(Chart& target) : chart(target) {}
  Chart& chart;
  Clock::duration update{};
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) override {
    if (!std::holds_alternative<PointerMoved>(event)) return EventResult::unhandled();
    const auto begin = Clock::now();
    const auto result = chart.handle_event(event, cx);
    update = Clock::now() - begin;
    return result;
  }
};

enum class Mode { idle, hover, pan, sealed, follow, full };
struct Group { Mode mode; std::string_view name; };
constexpr Group groups[]{
    {Mode::idle, "idle"}, {Mode::hover, "hover"}, {Mode::pan, "pan"},
    {Mode::sealed, "append_history"}, {Mode::follow, "append_follow"}, {Mode::full, "append_full"}};

Range following(std::size_t count) {
  return {static_cast<double>(count - 250'000), static_cast<double>(count - 1)};
}

bool run(Group group) {
  const auto mode = group.mode;
  const bool append = mode == Mode::sealed || mode == Mode::follow || mode == Mode::full;
  const bool rebuild = mode == Mode::pan || mode == Mode::follow || mode == Mode::full;
  // Fresh sample and identical update streams per group. Allocate and
  // generate each batch outside both update and redraw measurements.
  lab::charts::Scene scene;
  auto& chart = scene.chart;
  auto& source = scene.signal;
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(1160, 660), std::make_unique<PointerHost>(chart));
  window.draw_frame();
  PaintList list;
  const auto theme = workbench_theme({});
  Range view{0, static_cast<double>(initial - 1)};
  if (source.size() != initial || !chart.layout(bounds)) return false;
  if (mode == Mode::sealed || mode == Mode::pan) view = history;
  if (mode == Mode::follow) view = following(initial);
  if (chart.viewport().visible() != view && (!chart.viewport().show(view) || !chart.layout(bounds)))
    return false;
  chart.paint(list, theme);
  if (list.image_uploads().size() != 1 || !chart.metrics().vertices ||
      (mode != Mode::follow && !ink(chart, list, source.at(250'000)))) return false;
  const auto original_y = chart.y_range();
  std::array<Sample, batch_size> batch;
  Report report;
  for (std::size_t i = 0; i < warmup + rounds; ++i) {
    list.clear();
    const auto before = chart.metrics();
    if (i == warmup) report.start = before;
    const auto index = i % 2 ? 250'000u : 333'333u;
    auto peak = source.at(250'000);
    Clock::duration update{};
    if (append) {
      for (std::size_t k = 0; k < batch.size(); ++k) {
        const auto x = static_cast<double>(initial + batch_size * i + k);
        batch[k] = {x, std::sin(x / 672) + 0.16 * std::sin(x / 95)};
      }
      // Alternate signs so the previous bitmap cannot pass the ink check
      // merely by retaining a peak at the same distance from the right edge.
      batch[batch_size / 2].y = i % 2 ? -12.0 : 12.0;
      peak = batch[batch_size / 2];
      const auto start = Clock::now();
      if (!source.append(batch)) return false;
      update = Clock::now() - start;
      if (mode == Mode::follow) view = following(source.size());
      if (mode == Mode::full) view.high = static_cast<double>(source.size() - 1);
    } else if (mode == Mode::pan) {
      view = i % 2 ? history : shifted;
      const auto start = Clock::now();
      if (!chart.viewport().show(view)) return false;
      update = Clock::now() - start;
    } else if (mode == Mode::hover) {
      const auto plot = chart.plot();
      const auto x = static_cast<float>(Scale(view).unit(static_cast<double>(index)));
      window.dispatch_pointer_move({plot.origin.x + x * plot.size.width, plot.origin.y + 90});
      update = window.root_view_as<PointerHost>()->update;
    }
    const auto start = Clock::now();
    if (!chart.layout(bounds)) return false;
    const auto laid_out = Clock::now();
    chart.paint(list, theme);
    const auto done = Clock::now();
    if (i >= warmup) report.record(i - warmup, update, start, laid_out, done);
    const auto count = initial + (append ? (i + 1) * batch_size : 0);
    if (source.size() != count || !rendered(chart, list, before, view, count, rebuild, peak) ||
        (!rebuild && chart.y_range() != original_y) ||
        (mode == Mode::hover ? !tooltip(chart, list, source, index) : chart.hover().has_value())) {
      std::cerr << "step=" << i << " visible=" << chart.metrics().visible << ' ';
      return false;
    }
  }
  report.print(group.name, append ? batch_size : 0, source.size(), chart.metrics());
  return true;
}
} // namespace
} // namespace charts_cost

int main() {
  std::cout << "charts.cost initial=1000000 dpi=1 sampling=extrema input=injected"
            << " update=handler_or_show_or_append redraw=layout_plus_paint_list"
            << " upload=request_only gpu=0 physical_input=0\n";
  for (const auto group : charts_cost::groups) {
    if (!charts_cost::run(group)) {
      std::cerr << "charts.cost failed group=" << group.name << '\n';
      return 1;
    }
  }
  return 0;
}
