#pragma once

#include "cgpui/ui/grid_template.hpp"

namespace cgpui {

// Extra information needed to lay out descendants of a measured subgrid.
// Neither the signed sizes before edge clipping nor inherited names can
// be reconstructed from the CSSOM serialization.
struct GridSharedTracks {
  std::vector<float> signed_sizes;
  GridLineNames placement_names;
  float gap = 0;
};

} // namespace cgpui
