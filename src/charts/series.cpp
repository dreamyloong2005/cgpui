#include "series_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace cgpui::charts {

Series::Series() = default;
Series::~Series() = default;
Series::Series(Series&&) noexcept = default;
Series& Series::operator=(Series&&) noexcept = default;

std::size_t Series::size() const { return state_ ? state_->points.size() : 0; }
std::uint64_t Series::version() const { return state_ ? state_->version : 0; }

Sample Series::at(std::size_t index) const {
  if (index >= size()) throw std::out_of_range("series sample index");
  return state_->points[index];
}

bool Series::append(std::span<const Sample> samples) {
  if (samples.empty()) return true;
  const auto first = size();
  auto previous = first ? state_->points.back().x : -std::numeric_limits<double>::infinity();
  for (const auto& point : samples) {
    if (!std::isfinite(point.x) || point.x <= previous) return false;
    previous = point.x;
  }

  if (!state_) state_ = std::make_unique<State>();
  auto& points = state_->points;
  if (samples.size() > points.max_size() - first) return false;
  const auto count = first + samples.size();
  for (auto& [width, blocks] : state_->levels)
    blocks.resize((count - 1) / width + 1);
  points.insert(points.end(), samples.begin(), samples.end());

  // Extend the previous partial blocks; never rescan their old samples.
  for (std::size_t i = first; i < count; ++i) {
    const auto y = points[i].y;
    if (!std::isfinite(y)) continue;
    for (auto& [width, blocks] : state_->levels) {
      auto& block = blocks[i / width];
      if (!block.finite || y < points[block.low].y) block.low = i;
      if (!block.finite || y > points[block.high].y) block.high = i;
      ++block.finite;
    }
  }
  ++state_->version;
  return true;
}

std::optional<std::size_t> Series::nearest(double x) const {
  if (!size() || !std::isfinite(x)) return {};
  const auto& points = state_->points;
  const auto next = std::ranges::lower_bound(points, x, {}, &Sample::x);
  if (next == points.begin()) return 0;
  if (next == points.end()) return points.size() - 1;
  const auto index = static_cast<std::size_t>(next - points.begin());
  return x - points[index - 1].x <= next->x - x ? index - 1 : index;
}

} // namespace cgpui::charts
