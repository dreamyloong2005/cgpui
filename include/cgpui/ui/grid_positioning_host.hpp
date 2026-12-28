#pragma once

#include "cgpui/core/geometry.hpp"
#include <optional>

namespace cgpui {
class Element;

// A styled item can expose an absolutely positioned child whose actual
// containing block is the grid (CSS Grid §10.1) or an external block
// supplied on the child relative to that grid. Return the
// child's hypothetical margin-box origin in the item's local coordinates,
// or nullopt when the widget handles that child itself. Called after layout.
class GridPositioningHost {
 public:
  virtual ~GridPositioningHost() = default;
  [[nodiscard]] virtual std::optional<Point> grid_static_position(const Element& child) const = 0;
  // A horizontal RTL block can instead supply its right margin edge.
  // Grid subtracts the final shrink-to-fit width after measurement.
  [[nodiscard]] virtual bool grid_static_from_right(const Element& child) const;
};

} // namespace cgpui
