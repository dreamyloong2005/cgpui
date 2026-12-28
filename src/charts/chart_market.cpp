#include "chart_internal.hpp"

#include <utility>

namespace cgpui::charts {
namespace {

// Only add_market binds these callbacks, always to its original Market.
// Ordinary add(market, ...) is a close-price series, not a candle plot.
constexpr detail::MarketOps market_ops{
    .bars = [](const SeriesSource& source, Range x, std::size_t width, Sampling mode) {
      return static_cast<const Market&>(source).bars(x.low, x.high, width, mode);
    },
    .candle = [](const SeriesSource& source, std::size_t index) {
      return static_cast<const Market&>(source).candle(index);
    },
    .draw = detail::draw_market};

} // namespace

bool Chart::add_market(const Market& source, std::string name, Color up, Color down,
                       MarketStyle style, bool enabled) {
  if (!add(source, std::move(name), up, Kind::line, enabled)) return false;
  auto& trace = state_->traces.back();
  trace.market = &market_ops;
  trace.style = style;
  trace.down = down;
  return true;
}

bool Chart::set_market_style(std::size_t i, MarketStyle style) {
  if (i >= state_->traces.size()) return false;
  auto& t = state_->traces[i];
  if (!t.market || t.style == style) return false;
  t.style = style;
  if (t.enabled) state_->dirty = true;
  return true;
}

} // namespace cgpui::charts
