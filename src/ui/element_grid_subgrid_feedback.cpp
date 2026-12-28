#include "element_grid_feedback_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <utility>

namespace cgpui::grid_detail {

bool projects_inline(const Element& item, bool width) {
  const auto* grid = dynamic_cast<const GridElement*>(unwrap(&item));
  if (!grid) return false;
  const auto& t = grid->grid_template();
  return !t.lanes && t.shares_axis(width == (t.writing_mode == GridWritingMode::horizontal_tb));
}

// Grid §12.1 step 3 restarts column sizing from the authored tracks.
// Keep just the last fitted geometry for subgrids that need to reconstruct
// their independent rows from step 2, not the parent's growth limits.
void restart_columns(Axis& columns, const AxisSpec& spec, const Plan& plan) {
  Axis fresh(spec, plan, true);
  fresh.sizes.swap(columns.sizes);
  fresh.offsets.swap(columns.offsets);
  fresh.distributed_gap = columns.distributed_gap;
  columns = std::move(fresh);
}

// Size only the axis perpendicular to the shared contribution. A
// subgrid's standalone axis can be intrinsic even when its parent has a
// definite track. The inline/block order comes from the ancestor.
bool Layout::fit_projection(bool width, bool estimate) {
  if (estimate) return false;
  auto& shared = width == horizontal_ ? columns_ : rows_;
  auto& cross = width == horizontal_ ? rows_ : columns_;
  if (cross.inherited) {
    cross.position_inherited();
    return true;
  }
  const bool lanes = t_.lanes || input_.parent_tracks->projection;
  if (lanes && width && !cross.definite && cross.needs_measurement() &&
      !spec_.standalone_lane_columns) return false;
  shared.position_inherited();
  if (cross.needs_measurement()) measure(!width);
  Size natural{};
  (width ? natural.height : natural.width) = intrinsic_extent(cross);
  const auto content = resolve_stack_box(natural, style_, input_.constraints).content;
  cross.fit(width ? content.height : content.width);
  return true;
}

} // namespace cgpui::grid_detail
