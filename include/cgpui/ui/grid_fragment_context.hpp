#pragma once

#include "cgpui/ui/grid_page_sequence.hpp"

#include <optional>

namespace cgpui {

struct GridFragmentContext {
  float page_extent;
  std::optional<float> first_extent;
  GridFragmentainer host = GridFragmentainer::page;
  bool columns_axis = false;
  GridPageSequence sequence;
  // External containing block sits outside this fragmentation context.
  bool external_unfragmented = false;
  // Clipping ancestor's available interval from the initial destination.
  // Not a size constraint on this Grid or its containing block.
  std::optional<float> clip_extent;
};

} // namespace cgpui
