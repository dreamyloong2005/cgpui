#include "element_grid_subgrid_internal.hpp"
#include "element_grid_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

void adjust(Contribution& c, float inset, float floor) {
  const auto project = [&](float v) { return std::max(floor, v + inset); };
  c.min_content = project(c.min_content);
  c.max_content = project(c.max_content);
  c.transfer_cap = project(c.transfer_cap);
  c.outer_floor = project(c.outer_floor);
  if (c.minimum >= 0) c.minimum = project(c.minimum);
  if (c.synthetic_extent >= 0) c.synthetic_extent = project(c.synthetic_extent);
}

} // namespace

// Hypothetical edge items and automatic lanes can combine descendants
// from different subgrids. Compare in a common coordinate system without
// turning a valid minimum into the negative "automatic" sentinel.
void merge_projected(Contribution& best, const Contribution& item) {
  auto other = item;
  const float common = std::min(best.subgrid_inset, other.subgrid_inset);
  adjust(best, best.subgrid_inset - common, 0);
  adjust(other, other.subgrid_inset - common, 0);
  best.subgrid_inset = common;
  best.subgrid_edge = std::max(best.subgrid_edge, other.subgrid_edge);
  best.transfer_cap = std::max(std::min(best.transfer_cap, best.min_content),
                               std::min(other.transfer_cap, other.min_content));
  best.min_content = std::max(best.min_content, other.min_content);
  best.max_content = std::max(best.max_content, other.max_content);
  best.minimum = std::max(best.minimum, other.minimum);
  best.outer_floor = std::max(best.outer_floor, other.outer_floor);
}

// Grid §9: half-gutters are signed margins. Clamp only once, after
// opposite adjustments on shared lines have cancelled. The combined
// outside edges still contribute even when the content shrinks to zero.
void finish_projection(std::span<Contribution> items) {
  for (auto& c : items) {
    adjust(c, c.subgrid_inset, positive(c.subgrid_edge));
    c.subgrid_inset = c.subgrid_edge = 0;
  }
}

} // namespace cgpui::grid_detail
