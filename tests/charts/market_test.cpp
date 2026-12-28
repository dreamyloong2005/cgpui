#include "cgpui/charts/market.hpp"

#include "cgpui/raster/batch.hpp"
#include "../../src/charts/market_internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::charts;
constexpr auto gap = std::numeric_limits<double>::quiet_NaN();
constexpr auto inf = std::numeric_limits<double>::infinity();

// Reference scan over raw candles. In particular, the highest wick is
// independent of the highest closing price in a column.
bool matches(std::span<const Candle> raw, const Market& market, double left, double right,
             std::size_t width) {
  const auto bars = market.bars(left, right, width);
  const auto full = market.bars(left, right, width, Sampling::full);
  const auto column = [&](double x) {
    return std::min(width - 1, static_cast<std::size_t>((x - left) / (right - left) * width));
  };
  const auto valid = [&](std::size_t i) {
    const auto& c = raw[i];
    return std::isfinite(c.open) && std::isfinite(c.high) &&
           std::isfinite(c.low) && std::isfinite(c.close);
  };
  std::size_t seen = 0, n = 0, individual = 0;
  for (std::size_t i = 0; i < raw.size();) {
    if (raw[i].x < left || raw[i].x > right) { ++i; continue; }
    if (!valid(i)) { ++i; ++seen; continue; }
    const auto start = i;
    auto high = i, low = i;
    do {
      if (raw[i].high > raw[high].high) high = i;
      if (raw[i].low < raw[low].low) low = i;
      if (individual >= full.bars.size() ||
          full.bars[individual++] != MarketBar{i, i, i, i, raw[i]}) return false;
      ++i;
      ++seen;
    } while (i < raw.size() && raw[i].x <= right && valid(i) &&
             column(raw[i].x) == column(raw[start].x));
    const Candle expected{std::midpoint(raw[start].x, raw[i - 1].x), raw[start].open,
                          raw[high].high, raw[low].low, raw[i - 1].close};
    if (n >= bars.bars.size() ||
        bars.bars[n++] != MarketBar{start, i - 1, high, low, expected}) return false;
  }
  return n == bars.bars.size() && individual == full.bars.size() && seen == bars.visible &&
         full.visible == seen && full.inspected == seen && bars.inspected <= seen;
}

bool raster(bool ohlc) {
  cgpui::raster::Batch batch;
  if (!batch.reset(120, 100)) return false;
  Market market;
  if (!market.append(std::array{Candle{1, 3, 9, 1, 7}, Candle{3, 6, 8, 2, 4},
                                Candle{5, 5, 5, 5, 5}})) return false;
  detail::draw_market(batch, market.bars(0, 6, 120), Scale({0, 6}), Scale({0, 10}), 1,
                      {0, 1, 0}, {1, 0, 0}, ohlc);
  const auto channel = [&](unsigned x, unsigned y, unsigned c = 3) {
    return batch.bitmap.pixels.at(y * batch.bitmap.stride + x * 4 + c);
  };
  if (!channel(20, 15, 1) || !channel(60, 50, 0) || !channel(100, 50, 1) ||
      channel(20, 5) || channel(2, 50)) return false;
  if (ohlc) return channel(16, 70) && channel(24, 30) && !channel(16, 30) &&
                   !channel(24, 70) && !channel(16, 50);
  return channel(16, 50) && channel(24, 50) && !channel(16, 15) && channel(104, 50);
}
} // namespace

int main() {
  Market market;
  CHECK(market.append({}) && !market.version() && !market.nearest(1));
  CHECK(!market.append(std::array{Candle{1, 2, 4, 1, 3}, Candle{1, 0, 0, 0, 0}}));
  CHECK(!market.append(std::array{Candle{1, 2, 4, 1, 3}, Candle{2, 9, 8, 0, 7}}));
  CHECK(!market.append(std::array{Candle{inf, 0, 0, 0, 0}}) && market.size() == 0);
  constexpr std::size_t n = 131'072;
  std::vector<Candle> raw;
  raw.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    const double open = static_cast<double>(i % 20);
    raw.push_back({i + (i % 4) * 0.125, open, open + 10, open - 10, open + 1});
  }
  raw[70'012].high = raw[70'013].high = 1e9;
  raw[70'011].low = -1e9;
  raw[11'499].open = gap;
  raw[11'501].low = -inf;
  for (auto i = 8192; i < 9216; ++i) raw[i].high = gap;
  for (std::size_t i = 0; i < n; i += 129)
    CHECK(market.append(std::span{raw}.subspan(i, std::min<std::size_t>(129, n - i))));
  const auto version = market.version();
  CHECK(!market.append(std::array{raw.back()}) && market.version() == version && market.size() == n);
  CHECK(market.candle(70'012) == raw[70'012] && market.at(70'012).y == raw[70'012].close);
  CHECK(market.nearest(0.5625) == 0 && !market.nearest(inf) && std::isnan(market.at(11'499).y));
  const auto line = market.geometry(raw[11'498].x, raw[11'502].x, 1);
  CHECK(line.vertices.size() == 5 && line.vertices[2].start && line.vertices[3].start);
  const auto grouped = market.bars(0, raw.back().x, 1);
  CHECK(grouped.visible == n && grouped.bars.size() == 4 && grouped.inspected < n / 100);
  CHECK(grouped.bars.back().high == 70'012 && grouped.bars.back().low == 70'011);
  CHECK(grouped.bars.back().candle.close == raw.back().close);
  CHECK(market.bars(raw[8192].x, raw[9215].x, 1).bars.empty());
  CHECK(market.bars(raw[1024].x, raw[1024].x, 1).bars.at(0).first == 1024);
  CHECK(market.bars(0, inf, 1).bars.empty() && market.bars(1, 0, 1).bars.empty());
  CHECK(market.bars(0, 1, 0).bars.empty() && market.bars(0.1, 0.9, 1).bars.empty());
  for (std::size_t width : {1, 13, 257, 1024}) {
    CHECK(matches(raw, market, 0, raw.back().x, width));
    CHECK(matches(raw, market, 7854.4, 11503, width));
    CHECK(matches(raw, market, 69000.5, 70351.25, width));
  }
  const auto max = std::numeric_limits<double>::max();
  Market wide;
  CHECK(wide.append(std::array{Candle{-max, 0, 0, 0, 0}, Candle{max, 1, 1, 1, 1}}));
  CHECK(wide.bars(-max, max, 1).bars.at(0).candle == Candle{0, 0, 1, 0, 1});
  CHECK(wide.bars(-max, max, 2).bars.size() == 2);
  CHECK(raster(true) && raster(false));
  return 0;
}
