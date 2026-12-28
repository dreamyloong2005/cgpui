#include "cgpui/viewport/axis_index.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace cgpui {
namespace {

bool valid_extent(double value) { return value >= 1.0 / 64 && value <= 1'000'000; }

} // namespace

AxisIndex::AxisIndex(std::size_t count, double default_extent)
    : count_(count), default_(default_extent) {
  if (count > 0x7fff'ffffU || !valid_extent(default_extent))
    throw std::invalid_argument("Axis count or default extent out of range");
}

std::size_t AxisIndex::count() const { return count_; }
std::size_t AxisIndex::overrides() const { return sizes_.size(); }

double AxisIndex::extent(std::size_t index) const {
  if (index >= count_) return 0;
  const auto found = sizes_.find(index);
  return found == sizes_.end() ? default_ : found->second;
}

bool AxisIndex::resize(std::size_t index, double size) {
  if (index >= count_ || !valid_extent(size)) return false;
  const auto previous = extent(index);
  if (previous == size) return true;
  if (size == default_) sizes_.erase(index);
  else sizes_[index] = size;
  for (auto i = index + 1; i <= count_; i += i & -i) {
    auto& node = tree_[i];
    node.sum += size - previous;
    if (previous == default_) ++node.entries;
    if (size == default_ && --node.entries == 0) tree_.erase(i);
  }
  return true;
}

double AxisIndex::offset(std::size_t boundary) const {
  boundary = std::min(boundary, count_);
  double delta = 0;
  // Accumulate in the same order as the prefix search below, so boundaries
  // agree even when many fractional changes have been made.
  if (!tree_.empty()) {
    std::size_t i = 0;
    while (i < boundary) {
      i += std::bit_floor(boundary - i);
      if (const auto it = tree_.find(i); it != tree_.end()) delta += it->second.sum;
    }
  }
  return boundary * default_ + delta;
}

double AxisIndex::total() const { return offset(count_); }

std::size_t AxisIndex::index_at(double position) const {
  if (!(position > 0)) return 0;
  if (tree_.empty()) {
    if (position >= count_ * default_) return count_;
    auto index = static_cast<std::size_t>(position / default_);
    if (index * default_ > position) --index;
    else if ((index + 1) * default_ <= position) ++index;
    return index;
  }
  std::size_t index = 0;
  double delta = 0;
  for (auto step = std::bit_floor(count_); step; step >>= 1) {
    const auto next = index + step;
    if (next > count_) continue;
    const auto it = tree_.find(next);
    const auto candidate = delta + (it == tree_.end() ? 0 : it->second.sum);
    if (next * default_ + candidate <= position) {
      delta = candidate;
      index = next;
    }
  }
  return index;
}

AxisRange AxisIndex::visible(double start, double length, std::size_t overscan) const {
  const double limit = start + length;
  if (!(length > 0 && limit > 0 && start < total() && limit > start)) return {};
  const auto first = index_at(start);
  auto end = index_at(limit);
  if (end < count_ && offset(end) < limit) ++end;
  return {first - std::min(first, overscan), end + std::min(count_ - end, overscan)};
}

AxisAnchor AxisIndex::anchor(double position) const {
  const auto i = index_at(position);
  return {i, i == count_ ? 0 : std::max(0.0, position - offset(i))};
}

double AxisIndex::restore(AxisAnchor anchor, double viewport) const {
  const auto i = std::min(anchor.index, count_);
  double position = offset(i);
  if (i < count_) {
    const double limit = std::nextafter(offset(i + 1), position);
    position = std::min(limit, position + std::max(0.0, anchor.inset));
  }
  return std::min(position, std::max(0.0, total() - std::max(0.0, viewport)));
}

} // namespace cgpui
