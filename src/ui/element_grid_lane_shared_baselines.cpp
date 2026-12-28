#include "element_grid_lane_baselines_internal.hpp"
#include "element_grid_content_baseline_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

namespace cgpui::grid_detail {

bool shared_lane_axis(const GridElement* child, bool width) {
  if (!child) return false;
  const auto& t = child->grid_template();
  return t.shares_axis(width == (t.writing_mode == GridWritingMode::horizontal_tb));
}

namespace {

// Avoid an extra intrinsic probe (and consequent relayout) when there are
// no participating descendants on the subgridded axis.
bool has_participant(const GridElement& grid, bool width) {
  const auto& t = grid.grid_template();
  const bool cols = width == (t.writing_mode == GridWritingMode::horizontal_tb);
  for (const auto& node : grid.children()) {
    if (!node) continue;
    const auto* child = dynamic_cast<const GridElement*>(unwrap(node.get()));
    if (shared_lane_axis(child, width)) {
      if (has_participant(*child, width)) return true;
      continue;
    }
    const auto a = baseline_alignment(t, *node, cols);
    if (a == GridAlign::baseline || a == GridAlign::last_baseline) return true;
  }
  return false;
}

} // namespace

// Grid 3 §6.5: virtual placements determine track sizes, not final baseline
// groups. Reproject the descendants onto the tracks actually selected by
// the packing algorithm. A subgrid wrapper is not itself a participant.
bool lane_baseline_items(const Layout& layout, const Plan& plan, LayoutInput input,
                         const GridLaneLayout& result, bool width, const LaneParentFor& parent_for,
                         std::span<int> measured_at, std::vector<Contribution>& out) {
  ProjectionBudget budget;
  for (std::size_t i = 0; i < plan.items.size(); ++i) {
    const auto& area = result.areas[i];
    const Range range{area.track, area.span};
    auto parent = parent_for(i, range);
    const auto& item = plan.items[i];
    if (!shared_lane_axis(parent.owner, width)) {
      const float extent = width ? item.measured.width : item.measured.height;
      Contribution c{range, extent, extent};
      layout.record_baseline(c, *item.element, width);
      if (c.participant) out.push_back(c);
      continue;
    }
    if (!has_participant(*parent.owner, width)) continue;
    parent.projection = &budget;
    input.parent_tracks = &parent;
    auto size = item.measured;
    (width ? size.height : size.width) = area.stacking_size;
    input.constraints = {size, size};
    Layout::subgrid_contributions(width, input, out);
    if (budget.exceeded) return false;
    // The probe changed descendant bounds. Even if the selected track
    // and outer size are unchanged, apply the ancestor's shims afresh.
    measured_at[i] = unplaced;
  }
  return true;
}

} // namespace cgpui::grid_detail
