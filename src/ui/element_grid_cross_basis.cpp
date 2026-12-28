#include "element_grid_cross_basis_internal.hpp"

#include <algorithm>
#include <numeric>

namespace cgpui::grid_detail {

bool CrossBasis::final_estimate(const Axis& axis) {
  if (axis.inherited) return true;
  if (!axis.definite && (axis.percent || axis.gap_calculation)) return false;
  using Kind = GridTrack::Kind;
  return std::ranges::all_of(axis.sizing, [](const Sizing& s) {
    return s.collapsed || (s.minimum == Kind::pixels && s.maximum == Kind::pixels &&
                           s.base == s.limit);
  });
}

CrossBasis::CrossBasis(Axis& axis, const AxisSpec& spec, bool enabled, bool fitted) {
  if (!enabled) return;
  axis_ = &axis;
  if (fitted) return;
  if (axis.inherited) {
    axis.position_inherited();
    return;
  }
  // Only write the scratch positions, never the sizing functions or
  // limits. The actual sizing pass will replace these positions.
  const bool fixed = final_estimate(axis);
  if (!fixed) axis.indefinite.assign(axis.sizing.size() + 1, 0);
  for (std::size_t i = 0; i < axis.sizing.size(); ++i) {
    const auto& s = axis.sizing[i];
    const bool unknown = !s.collapsed && s.maximum != GridTrack::Kind::pixels;
    if (!fixed) axis.indefinite[i+1] = axis.indefinite[i] + unknown;
    axis.sizes[i] = unknown ? 0 : s.limit;
  }
  // Only distribute spare space early if all track sizes are definite.
  // Zero free space otherwise retains the normal uncollapsed gutters.
  const double natural = std::accumulate(axis.sizes.begin(), axis.sizes.end(), 0.0) + axis.gutter_size();
  axis.position(fixed && spec.available ? *spec.available : natural);
}

std::optional<float> CrossBasis::area(Range range) const {
  if (!axis_) return {};
  const auto& unknown = axis_->indefinite;
  if (!unknown.empty() && unknown[range.start] != unknown[range.end()]) return {};
  return axis_->length(range);
}

} // namespace cgpui::grid_detail
