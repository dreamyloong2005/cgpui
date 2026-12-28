#include "market_scene.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::charts {
using namespace cgpui;
using namespace cgpui::charts;

void MarketScene::advance() {
  const auto x = static_cast<double>(prices.size());
  const auto open = prices.size() ? prices.at(prices.size() - 1).y : 100.0;
  const auto close = open + std::sin(0.22 * x) + std::cos(2.17 * x) + std::sin(1.37 * x);
  const Candle next{x, open, std::max(open, close) + 0.9, std::min(open, close) - 0.9, close};
  if (!prices.append(std::array{next})) throw std::logic_error("Invalid candle");
}

MarketScene::MarketScene() {
  for (int i = 0; i < 1024; ++i) advance();
  const auto green = rgb(16, 156, 120);
  detail.add_market(prices, "Synthetic", green, rgb(220, 75, 86));
  detail.viewport().set_domain({0, 1023});
  detail.viewport().show({943, 1023});
  overview.add(prices, "Close", green, Kind::area);
  overview.set_overview(true);
}

AnyElement MarketScene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  WidgetTreeBuilder builder(cx);
  const auto [w, h] = cx.viewport_size;
  ready = detail.layout({{20, 54}, {w - 40, h - 314}}, cx.scale) &&
          overview.layout({{20, h - 246}, {w - 40, 62}}, cx.scale);
  if (ready) {
    overview.set_selection(detail.viewport().visible());
    detail.append_elements(builder, builder.root(), first_);
    overview.append_elements(builder, builder.root());
    const auto pick = detail.hover();
    const auto index = row_.value_or(pick ? pick->index : *prices.nearest(detail.viewport().visible().high));
    const auto start = std::min(index > 2 ? index - 2 : 0, prices.size() - rows_.size());
    selected_ = index - start;
    for (std::size_t i = 0; i < rows_.size(); ++i) {
      auto& row = rows_[i];
      const auto c = prices.candle(start + i);
      row = {std::to_string(start + i), tick_label(c.open, .01), tick_label(c.high, .01),
             tick_label(c.low, .01), tick_label(c.close, .01)};
      const auto label = "Open " + row[1] + ", high " + row[2] + ", low " + row[3] + ", close " + row[4];
      builder.add(builder.root(), WidgetNode{.name = "Candle " + row[0], .value = label,
          .patterns = {.selected = start + i == index},
          .bounds = {{20, h - 137 + 24.0F * i}, {w - 40, 24}}});
    }
  }
  builder.install(cx);
  first_ = !ready;
  return {};
}

void MarketScene::paint(PaintList& list, Size viewport) {
  const auto& t = theme_;
  const auto [w, h] = viewport;
  list.fill_rect({{}, viewport}, t.surface_alt);
  if (!ready) {
    list.fill_text({{20, 20}, {340, 25}}, t.text, "Resize to at least 380 × 514", t.font);
    return;
  }
  detail.paint(list, t);
  overview.paint(list, t);
  const std::string title = ohlc ? "OHLC" : "Candles";
  list.fill_text({{24, 15}, {220, 30}}, t.text, title + (playing ? "   /   Live" : "   /   Paused"), t.font, 18);
  const auto hint = w >= 850 ? "Space  Stream    M  Style    Shift + ← →  Inspect    J / K  Rows    Tab  Overview (arrow keys)"
                            : "M  Style";
  list.fill_text({{225, 19}, {w - 240, 22}}, t.text_muted, hint, t.font, 13);
  const char* fields[]{"Index", "Open", "High", "Low", "Close"};
  list.fill_rounded_rect({{20, h - 140 + 24.0F * selected_}, {w - 40, 24}}, t.hover, BorderRadii::all(4));
  for (std::size_t col = 0; col < 5; ++col) {
    const float step = (w - 40) / 5;
    const float x = 26 + step * col;
    list.fill_text({{x, h - 165}, {step - 6, 24}}, t.text_muted, fields[col], t.font, 12);
    for (std::size_t i = 0; i < rows_.size(); ++i) {
      list.fill_text({{x, h - 137 + 24.0F * i}, {step - 6, 24}}, t.text, rows_[i][col], t.font, 13);
    }
  }
}

EventResult MarketScene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (!ready) return EventResult::unhandled();
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (key && key->action == KeyAction::pressed && !key->modifiers.control && !key->modifiers.alt &&
      (key->key_code == 'M' || key->key_code == 32 || key->key_code == 'J' || key->key_code == 'K')) {
    if (key->key_code == 'M') {
      ohlc = !ohlc;
      detail.set_market_style(0, ohlc ? MarketStyle::ohlc : MarketStyle::candles);
    } else if (key->key_code == 32) playing = !playing;
    else {
      const auto pick = detail.hover();
      const auto at = row_.value_or(pick ? pick->index : *prices.nearest(detail.viewport().visible().high));
      row_ = key->key_code == 'J' ? (at ? at - 1 : 0) : std::min(at + 1, prices.size() - 1);
    }
    cx.request_render();
    return EventResult::consumed_event();
  }
  if (std::holds_alternative<PointerMoved>(event) || (key && key->action == KeyAction::pressed)) row_.reset();
  const auto before = overview.selection();
  const auto a = overview.handle_event(event, cx);
  if (overview.selection() != before) {
    if (auto selected = overview.selection()) detail.viewport().show(*selected);
    else detail.viewport().reset();
    row_.reset();
  }
  const auto b = detail.handle_event(event, cx);
  return a.consumed ? a : b;
}

} // namespace lab::charts
