#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <array>
#include <iostream>
#include <memory>
#include <optional>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::charts;

struct Host final : View {
  explicit Host(Chart& target) : chart(target) {}
  Chart& chart;
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    if (chart.layout({{}, cx.viewport_size}, cx.scale)) chart.append_elements(tree, tree.root(), true);
    tree.install(cx);
    return {};
  }
  void paint(PaintList& list, Size) override { chart.paint(list, workbench_theme({})); }
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) override {
    return chart.handle_event(event, cx);
  }
};
} // namespace

int main() {
  Series line;
  Market first, second;
  CHECK(line.append(std::array{Sample{0, 0}, Sample{1, 1}, Sample{2, 2}}));
  CHECK(first.append(std::array{Candle{0, 12, 20, 6, 18}, Candle{1, 8, 22, 5, 18}, Candle{2, 10, 20, 6, 18}}));
  CHECK(second.append(std::array{Candle{0, 34, 48, 32, 40}, Candle{1, 65, 90, 30, 40}, Candle{2, 45, 60, 38, 40}}));
  Chart chart({51});
  constexpr Color up{0, 1, 0, 1}, down{1, 0, 0, 1};
  CHECK(chart.add(line, "Line", up));
  CHECK(chart.add_market(first, "First", up, down));
  CHECK(chart.add_market(second, "Second", up, down, MarketStyle::ohlc));
  // The same source as trace 1, but ordinary SeriesSource semantics.
  CHECK(chart.add(first, "Close", down));
  CHECK(!chart.add_market(second, "Overflow", up, down));
  CHECK(!chart.set_market_style(0, MarketStyle::ohlc) && !chart.set_market_style(3, MarketStyle::ohlc));
  CHECK(!chart.set_kind(1, Kind::area) && !chart.set_kind(2, Kind::scatter));

  // Six pixels right of the central wick: filled in a candle body,
  // transparent between the two ticks of an OHLC bar.
  constexpr Size size{496, 360};
  const auto bodies = [&](bool a, bool b) {
    if (!chart.layout({{}, size})) return false;
    PaintList list;
    chart.paint(list, workbench_theme({}));
    if (list.image_uploads().size() != 1) return false;
    const auto& image = list.image_uploads()[0]->bitmap;
    const auto ink = [&](double price) {
      const auto row = static_cast<std::size_t>((1 - Scale(chart.y_range()).unit(price)) * image.height);
      return image.pixels.at(row * image.stride + (image.width / 2 + 6) * 4 + 3) != 0;
    };
    return ink(13) == a && ink(50) == b;
  };
  CHECK(bodies(true, false));
  const auto initial = chart.metrics();
  CHECK(initial.visible == 12 && chart.y_range().high >= 90);
  CHECK(chart.set_market_style(1, MarketStyle::ohlc) && bodies(false, false));
  CHECK(chart.set_market_style(2, MarketStyle::candles) && bodies(false, true));
  CHECK(chart.metrics().queries == initial.queries && chart.metrics().builds == initial.builds + 2);

  TestApp app;
  chart.request_upload();
  auto w = app.open_window(WindowOptions{}.size(size), std::make_unique<Host>(chart));
  w.dispatch_window_focus(true);
  w.draw_frame();
  const auto point = [&](double price) {
    const auto plot = chart.plot();
    const float v = static_cast<float>(1 - Scale(chart.y_range()).unit(price));
    w.dispatch_pointer_move({plot.origin.x + plot.size.width / 2, plot.origin.y + v * plot.size.height});
    w.draw_frame();
  };
  const auto picked = [&](std::size_t series, Sample sample, std::optional<Candle> candle) {
    const auto hit = chart.hover();
    return hit && hit->series == series && hit->index == 1 && hit->point == sample && hit->candle == candle;
  };
  const auto step = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = true}});
    w.draw_frame();
  };
  const auto ready = chart.metrics();
  point(1);
  CHECK(picked(0, line.at(1), std::nullopt));
  step(40);
  CHECK(picked(1, first.at(1), first.candle(1)));
  step(40);
  CHECK(picked(2, second.at(1), second.candle(1)));
  step(40);
  CHECK(picked(3, first.at(1), std::nullopt));
  point(40);
  CHECK(picked(2, second.at(1), second.candle(1)));
  point(18);
  CHECK(picked(1, first.at(1), first.candle(1)));
  CHECK(chart.metrics().queries == ready.queries && chart.metrics().uploads == ready.uploads);

  CHECK(chart.toggle(1));
  w.draw_frame();
  CHECK(picked(3, first.at(1), std::nullopt));
  step(38);
  CHECK(picked(2, second.at(1), second.candle(1)));
  CHECK(chart.toggle(2));
  w.draw_frame();
  CHECK(!chart.hover() && chart.metrics().visible == 6 && chart.y_range().high < 22);
  CHECK(chart.toggle(1));
  w.draw_frame();
  CHECK(chart.metrics().visible == 9 && chart.y_range().high >= 22 && chart.y_range().high < 30);
  point(18);
  CHECK(picked(1, first.at(1), first.candle(1)));
  return 0;
}
