#pragma once

#include "element_grid_internal.hpp"
#include <map>

namespace cgpui::grid_detail {

// Shared by live layouts and premeasured grid-axis subjects.
struct BaselineGroup {
  float distance = -std::numeric_limits<float>::infinity();
  float limit = std::numeric_limits<float>::infinity();
  float anchored = -std::numeric_limits<float>::infinity();
  int count = 0;
  void include(float from_edge);
  void constrain_end(float from_edge, float slack, bool content);
  [[nodiscard]] float target() const;
};

// No allocated axis in §12.5; only final placement can move a sharing group.
void baseline_groups(std::span<Contribution> items,
                     std::map<const Element*, std::optional<float>>& shifts,
                     const Axis* allocated);

} // namespace cgpui::grid_detail
