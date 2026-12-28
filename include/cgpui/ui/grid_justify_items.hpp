#pragma once

#include "cgpui/ui/grid_alignment.hpp"

namespace cgpui {

// CSS Align §7.1. Bare legacy needs the parent's computed value; an
// explicit position survives as a legacy keyword in descendant contexts.
enum class GridLegacy { none, bare, position };

// A computed justify-items, suitable for passing to a child CSS context.
// A legacy position is one of left, right or center and excludes unsafe.
struct GridJustifyItems {
  GridAlign alignment = GridAlign::normal;
  bool legacy = false;
  bool unsafe = false;
};

} // namespace cgpui
