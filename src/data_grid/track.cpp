#include "grid_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::data_grid_detail {

void Track::clamp() {
  scroll = std::clamp(scroll, 0.0, std::max(0.0, axis.total() - length));
}

void Track::reveal(std::size_t index) {
  if (index < frozen) return;
  const auto prefix = axis.offset(frozen);
  const auto first = axis.offset(index);
  const auto end = axis.offset(index + 1);
  if (first < scroll + prefix || end - first >= length - prefix) scroll = first - prefix;
  else if (end > scroll + length) scroll = end - length;
  clamp();
}

AxisAnchor Track::anchor() const {
  return axis.anchor(scroll + axis.offset(frozen));
}

void Track::restore(AxisAnchor anchor) {
  const auto prefix = axis.offset(frozen);
  scroll = axis.restore(anchor, length - prefix) - prefix;
  clamp();
}

bool Track::layout(float start, double available, std::size_t limit) {
  length = std::max(0.0, available);
  clamp();
  slots.clear();
  if (length == 0) return true;
  const auto prefix = std::min(axis.offset(frozen), length);
  auto fixed = axis.visible(0, prefix);
  auto body = axis.visible(scroll + prefix, length - prefix);
  fixed.end = std::min(fixed.end, frozen);
  if (body.end) body.first = std::min(body.end, std::max(body.first, frozen));
  const auto append = [&](AxisRange range, double delta, double low) {
    if (range.end - range.first > limit - slots.size()) return false;
    for (auto i = range.first; i < range.end; ++i) {
      // Subtract the large double offset before converting to local floats.
      const double origin = axis.offset(i) - delta;
      const double end = axis.offset(i + 1) - delta;
      const float a = start + static_cast<float>(std::max(low, origin));
      const float b = start + static_cast<float>(std::min(length, end));
      if (b > a) slots.push_back({i, start + static_cast<float>(origin), a, b});
    }
    return true;
  };
  return append(fixed, 0, 0) && append(body, scroll, prefix);
}

const Slot* Track::hit(float coordinate) const {
  const auto it = std::ranges::upper_bound(slots, coordinate, {}, &Slot::high);
  return it != slots.end() && coordinate >= it->low ? &*it : nullptr;
}

const Slot* Track::find(std::size_t index) const {
  const auto it = std::ranges::lower_bound(slots, index, {}, &Slot::index);
  return it != slots.end() && it->index == index ? &*it : nullptr;
}

} // namespace cgpui::data_grid_detail
