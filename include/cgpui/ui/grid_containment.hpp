#pragma once

namespace cgpui {

enum class GridSizeContainment { none, inline_size, size };

// Keep the two properties independent: resetting contain does not remove
// the formatting context or sizing constraints of a query container.
struct GridContainment {
  GridSizeContainment size = GridSizeContainment::none;
  GridSizeContainment container_type = GridSizeContainment::none;
  bool layout = false;
  bool paint = false;
  bool style = false;

  [[nodiscard]] bool independent() const;
  [[nodiscard]] bool contains_size(bool inline_axis) const;
};

} // namespace cgpui
