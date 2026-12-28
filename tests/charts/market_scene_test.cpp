#include "../../examples/charts/market_scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(980, 740), std::make_unique<lab::charts::MarketScene>());
  auto& s = *w.root_view_as<lab::charts::MarketScene>();
  auto& view = s.detail.viewport();
  w.draw_frame();
  CHECK(s.ready && s.detail.metrics().visible == 81 && s.overview.metrics().visible == 1024);
  CHECK(s.overview.selection() == view.visible());
  const auto frame = observer.latest(w);
  CHECK(frame && frame->nodes.size() < 20);
  CHECK(std::ranges::count_if(frame->nodes, [](const NodeSample& n) {
    return n.name.starts_with("Candle ") && n.value.contains("Open ") && n.value.contains("close ");
  }) == 5);
  const auto mid = [](Rect plot, float u) {
    return Point{plot.origin.x + plot.size.width * u, plot.origin.y + plot.size.height / 2};
  };
  w.dispatch_pointer_move(mid(s.detail.plot(), 0.5F));
  w.draw_frame();
  const auto hit = s.detail.hover();
  CHECK(hit && hit->index == 983 && hit->candle == s.prices.candle(983));
  w.dispatch_keystroke({.key_code = 'J'});
  w.draw_frame();
  CHECK(std::ranges::any_of(observer.latest(w)->nodes, [](const NodeSample& n) {
    return n.name == "Candle 980";
  })); // 982 - two preceding rows, even when the pointer hasn't moved.
  const auto inspect = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = true}});
    w.draw_frame();
  };
  inspect(39); // Return from J/K row review to the original chart sample.
  CHECK(s.detail.hover() && s.detail.hover()->index == 984 && s.detail.hover()->candle == s.prices.candle(984));
  CHECK(std::ranges::any_of(observer.latest(w)->nodes, [](const NodeSample& n) {
    return n.name == "Candle 986";
  }));
  const auto m = s.detail.metrics();
  w.dispatch_keystroke({.key_code = 'M'});
  w.draw_frame();
  CHECK(s.ohlc && s.detail.metrics().queries == m.queries && s.detail.metrics().uploads == m.uploads + 1);
  s.advance();
  w.draw_frame();
  CHECK(view.visible() == charts::Range{944, 1024});
  const auto all = s.overview.plot();
  const auto cached = s.overview.metrics();
  w.dispatch_pointer_button(MouseButton::left, true, mid(all, 0.75F));
  w.dispatch_pointer_move(mid(all, 0.25F));
  w.draw_frame();
  CHECK(view.visible() == charts::Range{256, 768});
  w.dispatch_keystroke({.key_code = 27});
  w.draw_frame();
  CHECK(view.visible() == charts::Range{944, 1024});
  w.dispatch_pointer_button(MouseButton::left, true, mid(all, 0.75F));
  w.dispatch_pointer_button(MouseButton::left, false, mid(all, 0.25F));
  w.draw_frame();
  CHECK(view.visible() == charts::Range{256, 768});
  CHECK(s.overview.metrics().uploads == cached.uploads);
  const auto frozen = s.detail.metrics();
  s.advance();
  w.draw_frame();
  CHECK(s.detail.metrics().uploads == frozen.uploads && s.detail.metrics().queries == frozen.queries);
  CHECK(s.overview.metrics().visible == 1026 && view.visible() == charts::Range{256, 768});
  inspect(39);
  CHECK(!s.detail.hover() && view.visible() == charts::Range{256, 768}); // Overview owns focus.

  // Missing OHLC bars break the run even when their closes are finite.
  const auto missing = std::numeric_limits<double>::quiet_NaN();
  CHECK(s.prices.append(std::array{charts::Candle{1026, missing, 5, 1, 3},
                                   charts::Candle{1027, 2, 5, missing, 3},
                                   charts::Candle{1028, 2, 5, 1, 3}}));
  view.reset();
  w.draw_frame();
  const auto current = observer.latest(w);
  const auto main = std::ranges::find(current->nodes, "Chart", &NodeSample::name);
  CHECK(main != current->nodes.end() && main->element_id);
  w.focus(*main->element_id);
  const auto full = s.detail.metrics();
  inspect(37);
  CHECK(s.detail.hover() && s.detail.hover()->index == 1028 && s.detail.hover()->candle == s.prices.candle(1028));
  inspect(37);
  CHECK(s.detail.hover() && s.detail.hover()->index == 1025 && s.detail.hover()->candle == s.prices.candle(1025));
  inspect(39);
  CHECK(s.detail.hover() && s.detail.hover()->index == 1028 && s.detail.hover()->candle == s.prices.candle(1028));
  CHECK(s.detail.metrics().queries == full.queries && s.detail.metrics().uploads == full.uploads);
  return 0;
}
