#include "placement_trace_internal.hpp"

#include "flex_trace_internal.hpp"
#include "grid_trace_internal.hpp"

namespace cgpui::detail {

PlacementTrace::PlacementTrace(std::size_t limit, FlexTrace* flexes, GridTrace* grids)
    : limit_(limit), flexes_(flexes), grids_(grids) {
  if (flexes) flexes->placements = this;
  if (grids) grids->placements = this;
}

void PlacementTrace::enter(const Element& owner) {
  replace(owner, false);
}

void PlacementTrace::grid(const Element& owner) {
  // Release the previous subtree before any growing child claims quota.
  replace(owner, true);
}

void PlacementTrace::leave(const Element& owner) noexcept {
  if (auto it = ranges_.find(&owner); it != ranges_.end()) it->second.last = serial_;
}

void PlacementTrace::replace(const Element& owner, bool grid) {
  if (auto old = ranges_.find(&owner); old != ranges_.end()) {
    const auto range = old->second;
    auto pos = order_.lower_bound(range.first);
    while (pos != order_.end() && pos->first <= range.last) {
      auto entry = ranges_.find(pos->second);
      if (entry->second.grid) {
        if (grids_) grids_->discard(entry->first);
      } else if (flexes_) flexes_->discard(entry->first);
      ranges_.erase(entry);
      pos = order_.erase(pos);
    }
  }
  if (ranges_.size() >= limit_) return;
  ++serial_;
  order_.emplace(serial_, &owner);
  ranges_.emplace(&owner, Range{serial_, serial_, grid});
}

} // namespace cgpui::detail
