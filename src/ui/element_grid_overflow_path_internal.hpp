#pragma once

#include "cgpui/ui/grid_overflow.hpp"

namespace cgpui {
class StyledElement;
class Element;

namespace grid_detail {

// CSS 2 §11.1.1: flow descendants and absolute descendants may see
// different ancestor clips. Each mask tracks both physical axes.
struct OverflowPath {
  struct Axes { bool x = true, y = true; };
  Axes flow, containing;

  [[nodiscard]] OverflowPath descend(const StyledElement& host, const Element& child,
                                     GridOverflowAxes overflow) const;
};

} // namespace grid_detail
} // namespace cgpui
