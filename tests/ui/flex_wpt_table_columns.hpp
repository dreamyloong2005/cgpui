#pragma once

#include "cgpui/ui/flex_table.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>
#include <vector>

namespace flex_wpt {

inline cgpui::FlexTableMetrics cell_flex_metrics(const cgpui::FlexElement& flex, float width, cgpui::DpiScale scale) {
  cgpui::LayoutInput input{.scale=scale};
  input.constraints.max_size.width = std::max(width, flex.box_style().preferred_size.width);
  auto high = flex.layout(input).size;
  input.constraints.max_size.width = 0;
  return {flex.layout(input).size, high};
}

// Single, non-spanning row. Extra space goes to automatic columns first.
class TableColumns {
  struct Track { float low, high; bool automatic; };
  std::vector<Track> tracks_;
  float low_ = 0, high_ = 0;
  int auto_count_ = 0;
 public:
  void add(const cgpui::FlexTableMetrics& sizes, bool automatic) {
    const auto lo = sizes.minimum.width, hi = std::max(lo, sizes.maximum.width);
    tracks_.push_back({lo, hi, automatic});
    low_ += lo; high_ += hi;
    auto_count_ += automatic;
  }

  float width(std::size_t index, float space, bool fixed) const {
    const auto& t = tracks_.at(index);
    space = std::max(0.f, space);
    if (fixed || space < low_) return space / tracks_.size();
    if (space < high_)
      return t.low + (t.high - t.low) * (space - low_) / (high_ - low_);
    if (auto_count_ && !t.automatic) return t.high;
    return t.high + (space - high_) / (auto_count_ ? auto_count_ : tracks_.size());
  }
};

} // namespace flex_wpt
