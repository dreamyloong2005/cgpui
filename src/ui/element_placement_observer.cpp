#include "element_placement_observer_internal.hpp"

#include "element_flex_observer_internal.hpp"
#include "element_grid_observer_internal.hpp"

#include <utility>

namespace cgpui::flex_detail {

// Intrinsic probes (including collapsed struts) are not placements. The
// caller restores both observers only when the result can be reused.
PlacementScope::PlacementScope(const Element& owner, LayoutInput& input)
    : owner_(owner), flex_(std::exchange(input.flex_observer, nullptr)),
      grid_(std::exchange(input.grid_observer, nullptr)),
      sink_(flex_ ? flex_->placements : grid_ ? grid_->placements : nullptr) {
  if (sink_) sink_->enter(owner_);
}

PlacementScope::~PlacementScope() {
  if (sink_) sink_->leave(owner_);
}

void PlacementScope::restore(LayoutInput& input) const {
  input.flex_observer = flex_;
  input.grid_observer = grid_;
}

} // namespace cgpui::flex_detail

namespace cgpui::grid_detail {

// Grid may reuse a child's measurement for its final placement. Enter
// before measuring, without suppressing either child observer.
PlacementScope::PlacementScope(const Element& owner, const LayoutInput& input)
    : owner_(owner), sink_(input.grid_observer ? input.grid_observer->placements :
                           input.flex_observer ? input.flex_observer->placements : nullptr) {
  if (sink_) sink_->grid(owner_);
}

PlacementScope::~PlacementScope() {
  if (sink_) sink_->leave(owner_);
}

} // namespace cgpui::grid_detail
