#include "cgpui/charts/market.hpp"
#include "cgpui/charts/scale.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace cgpui::charts {

struct Market::State {
  struct Block {
    std::size_t high = 0, low = 0, finite = 0;
  };
  struct Level {
    std::size_t width;
    std::vector<Block> blocks;
  };
  Series closes;
  std::vector<Candle> raw;
  std::array<Level, 3> levels{{{1024, {}}, {128, {}}, {16, {}}}};
};

Market::Market() = default;
Market::~Market() = default;
Market::Market(Market&&) noexcept = default;
Market& Market::operator=(Market&&) noexcept = default;

std::size_t Market::size() const { return state_ ? state_->raw.size() : 0; }
std::uint64_t Market::version() const { return state_ ? state_->closes.version() : 0; }
Candle Market::candle(std::size_t index) const {
  if (index >= size()) throw std::out_of_range("market candle index");
  return state_->raw[index];
}
Sample Market::at(std::size_t index) const {
  if (index >= size()) throw std::out_of_range("market sample index");
  return state_->closes.at(index);
}
std::optional<std::size_t> Market::nearest(double x) const {
  return state_ ? state_->closes.nearest(x) : std::nullopt;
}
SeriesGeometry Market::geometry(double left, double right, std::size_t pixels, Sampling mode) const {
  return state_ ? state_->closes.geometry(left, right, pixels, mode) : SeriesGeometry{};
}

bool Market::append(std::span<const Candle> candles) {
  if (candles.empty()) return true;
  const auto first = size();
  if (candles.size() > std::vector<Candle>{}.max_size() - first) return false;
  auto previous = first ? state_->raw.back().x : -std::numeric_limits<double>::infinity();
  std::vector<Sample> closes;
  closes.reserve(candles.size());
  for (const auto& c : candles) {
    if (!std::isfinite(c.x) || c.x <= previous) return false;
    previous = c.x;
    const bool finite = std::isfinite(c.open) && std::isfinite(c.high) &&
                        std::isfinite(c.low) && std::isfinite(c.close);
    if (finite && (c.high < std::max(c.open, c.close) || c.low > std::min(c.open, c.close)))
      return false;
    closes.push_back({c.x, finite ? c.close : std::numeric_limits<double>::quiet_NaN()});
  }

  // Prepare all potentially allocating storage before publishing the close
  // series. Avoid exact-size reserve on every single-candle append.
  if (!state_) state_ = std::make_unique<State>();
  const auto count = first + candles.size();
  auto& raw = state_->raw;
  if (count > raw.capacity()) raw.reserve(std::min(raw.max_size(), std::max(count, first * 2)));
  for (auto& [width, blocks] : state_->levels) blocks.resize((count - 1) / width + 1);
  if (!state_->closes.append(closes)) return false;
  raw.insert(raw.end(), candles.begin(), candles.end());
  for (auto i = first; i < count; ++i) {
    if (!std::isfinite(closes[i - first].y)) continue;
    for (auto& [width, blocks] : state_->levels) {
      auto& block = blocks[i / width];
      if (!block.finite || raw[i].high > raw[block.high].high) block.high = i;
      if (!block.finite || raw[i].low < raw[block.low].low) block.low = i;
      ++block.finite;
    }
  }
  return true;
}

MarketGeometry Market::bars(double left, double right, std::size_t pixels, Sampling mode) const {
  MarketGeometry out;
  if (!size() || !pixels || !std::isfinite(left) || !std::isfinite(right) || left > right)
    return out;
  const auto& raw = state_->raw;
  const auto begin = std::ranges::lower_bound(raw, left, {}, &Candle::x);
  const auto end = std::ranges::upper_bound(begin, raw.end(), right, {}, &Candle::x);
  out.visible = static_cast<std::size_t>(end - begin);
  const auto stop = static_cast<std::size_t>(end - raw.begin());
  const Scale x({left, right});
  const auto column = [&](std::size_t i) {
    const auto n = static_cast<double>(pixels);
    const double slot = x.unit(raw[i].x) * n;
    return slot >= n ? pixels - 1 : static_cast<std::size_t>(slot);
  };
  std::size_t previous = 0;
  for (auto i = stop - out.visible; i < stop;) {
    const auto col = column(i);
    State::Block part{i, i, 1};
    std::size_t consumed = 1;
    if (mode != Sampling::full) {
      for (const auto& [width, blocks] : state_->levels) {
        if (stop - i < width || i % width) continue;
        const auto& block = blocks[i / width];
        // Mixed blocks must be split, even if all samples fit one pixel.
        if (block.finite && (block.finite != width || column(i + width - 1) != col)) continue;
        consumed = width;
        part = block;
        break;
      }
    }
    ++out.inspected;
    const auto last = i + consumed - 1;
    if (part.finite && (consumed > 1 || std::isfinite(state_->closes.at(i).y))) {
      if (mode == Sampling::full || out.bars.empty() || col != previous || out.bars.back().last + 1 != i)
        out.bars.push_back({i, i, part.high, part.low, raw[i]});
      auto& bar = out.bars.back();
      bar.last = last;
      if (raw[part.high].high > raw[bar.high].high) bar.high = part.high;
      if (raw[part.low].low < raw[bar.low].low) bar.low = part.low;
      bar.candle = {std::midpoint(raw[bar.first].x, raw[last].x), raw[bar.first].open,
                    raw[bar.high].high, raw[bar.low].low, raw[last].close};
      previous = col;
    }
    i += consumed;
  }
  return out;
}

} // namespace cgpui::charts
