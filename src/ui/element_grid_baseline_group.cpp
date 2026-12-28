#include "element_grid_baseline_group_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::grid_detail {
namespace {

int key(const Contribution& c) {
  return c.last_baseline ? -c.range.end() : c.range.start;
}

} // namespace

void BaselineGroup::include(float from_edge) {
  ++count;
  distance = std::max(distance, from_edge);
}

void BaselineGroup::constrain_end(float from_edge, float slack, bool content) {
  // Align §§4.2, 9.3: one safe fallback for the entire group. Each
  // member has its own area, not necessarily just the shared end row.
  limit = std::min(limit, from_edge + slack);
  // Content alignment can reduce its extra padding to zero, but
  // cannot slide the aligned border or take negative padding.
  if (content) anchored = std::max(anchored, from_edge);
}

float BaselineGroup::target() const {
  return std::max(anchored, std::min(distance, limit));
}

void baseline_groups(std::span<Contribution> items,
                     std::map<const Element*, std::optional<float>>& shifts,
                     const Axis* allocated) {
  shifts.clear();
  std::map<int, BaselineGroup> groups;
  for (auto& c : items) {
    if (!c.participant) continue;
    // §5.4: a safe end or auto margin that actually falls back to
    // start is not a coordinated end edge for content alignment.
    if (allocated && c.conditional_edge && c.baseline_extent > allocated->length(c.range)) {
      c.participant = nullptr;
      continue;
    }
    auto& group = groups[key(c)];
    group.include(c.baseline_distance);
    if (allocated && c.last_baseline)
      group.constrain_end(c.baseline_distance, allocated->length(c.range) - c.baseline_extent, c.content_edge);
  }
  for (auto& c : items) {
    if (!c.participant) continue;
    const auto& group = groups.at(key(c));
    if (group.count < 2) {
      // Still supplies the row baseline (§11.6), with singleton placement.
      shifts[c.participant] = std::nullopt;
      continue;
    }
    const float shift = group.target() - c.baseline_distance;
    shifts[c.participant] = shift;
    if (allocated || !shift) continue;
    c.min_content += shift;
    c.max_content += shift;
    c.transfer_cap += shift;
    if (c.minimum >= 0) c.minimum += shift;
    c.outer_floor += shift;
  }
}

} // namespace cgpui::grid_detail
