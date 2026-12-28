#include "element_grid_break_propagation_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_block_breaks_internal.hpp"

namespace cgpui::grid_detail {
namespace {

// A leaf grid with no edge requests can keep its normal measurement
// reuse. Inspect direct children only, not the whole tree at each level.
bool may_propagate(const GridElement& grid) {
  for (const auto& child : grid.children()) {
    if (!child || child->position() != Position::relative) continue;
    const auto& rules = child->grid_placement().breaks;
    if (rules.before != GridBreak::automatic || rules.after != GridBreak::automatic ||
        dynamic_cast<const GridElement*>(unwrap(child.get())) || break_stack(*child)) return true;
  }
  return false;
}

} // namespace

BreakCapture::BreakCapture(GridLayout* outer, ParentTracks& binding, FragmentSources* flow)
    : outer_(outer), binding_(binding), flow_(flow) {
  if (!outer) return;
  if (!binding.owner) {
    wrappers_ = wrapper_breaks(binding);
    binding.wrappers = wrappers_.get();
    return;
  }
  const auto& grid = binding.owner->grid_template();
  if (grid.shares_axis(true) || grid.shares_axis(false)) {
    binding.snapshot = &outer->subgrids.emplace_back();
  } else if (flow || may_propagate(*binding.owner)) {
    standalone_ = std::make_unique<GridLayout>();
    binding.snapshot = standalone_.get();
  }
}

// Keep each direct request adjacent to that item's propagated requests
// in order-modified flow order. A later page side wins (CSS Break §4.3).
void capture_breaks(GridLayout& result, const Item& item, const WrapperBreaks* wrappers) {
  const auto& b = item.element->grid_placement().breaks;
  if (b.before != GridBreak::automatic || b.after != GridBreak::automatic ||
      b.avoid_inside || b.inside != GridBreak::automatic)
    result.item_breaks.push_back({item.rows.start, item.rows.end(),
                                  item.columns.start, item.columns.end(), b});
  if (break_stack(*item.element))
    block_edges(result, *item.element, {item.rows.start, item.rows.end(),
        item.columns.start, item.columns.end(), {}}, wrappers);
}

} // namespace cgpui::grid_detail
