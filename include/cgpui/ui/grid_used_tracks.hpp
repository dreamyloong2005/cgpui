#pragma once

#include "cgpui/ui/grid_shared_tracks.hpp"
#include "cgpui/ui/grid_template.hpp"

namespace cgpui {

struct GridUsedTracks {
  std::vector<float> sizes;
  std::vector<float> offsets;
  GridLineNames names;
  int explicit_start = 0;
  int explicit_count = 0;
  bool subgrid = false;
  std::optional<GridSharedTracks> shared;
  bool stacking = false; // Break ranges on a stacking axis are not CSS tracks.

  [[nodiscard]] std::string resolved_css() const;
};

} // namespace cgpui
