#pragma once

#include "element_grid_subgrid_internal.hpp"

namespace cgpui::grid_detail {

// Each shared grid keeps a span and outer insets in the track owner's
// coordinates. No reference into a temporary nested Layout survives.
struct BaselineGap {
  std::shared_ptr<const BaselineGap> parent;
  Range range;
  float start, end, intrinsic_gutter;
  bool reverse, custom;
  float gap, percent, offset;
  GridCalculation calculation;
};

struct GapProjection {
  GapProjection(const GapProjection* outer, const SharedAxis& from, const AxisSpec& local,
                float start, float end, float gutter, bool custom);
  [[nodiscard]] std::shared_ptr<const BaselineGap> capture() const;

 private:
  const GapProjection* outer_;
  BaselineGap current_;
  bool needed_;
  mutable std::shared_ptr<const BaselineGap> saved_;
  [[nodiscard]] std::shared_ptr<const BaselineGap> save() const;
};

void resolve_baseline_gaps(Contribution& c, const Axis& axis);

} // namespace cgpui::grid_detail
