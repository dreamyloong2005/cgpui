#pragma once

#include "element_grid_lanes_internal.hpp"

namespace cgpui::grid_detail {

// Orthogonal items can have a different stacking contribution before
// assignment. The used layout still packs the fully wrapped margin boxes.
class LaneInlineProbe {
 public:
  LaneInlineProbe(const GridTemplate&, const Plan&, LayoutInput, const GridLaneOptions&);
  [[nodiscard]] float extent(float packed, const Axis& axis, std::span<const LaneItem> items,
                             GridLaneOptions options, float gap) const;

 private:
  std::vector<std::optional<float>> widths_;
};

} // namespace cgpui::grid_detail
