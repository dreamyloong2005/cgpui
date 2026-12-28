#pragma once

#include "cgpui/ui/grid_template.hpp"

namespace cgpui::grid_detail {

// Addition and interpolation traverse the same track structure. When
// components are incompatible, addition replaces and interpolation flips.
struct GridMix {
  float progress;
  bool additive;

  [[nodiscard]] bool use_to() const;
  [[nodiscard]] float number(float a, float b) const;
  [[nodiscard]] GridCalculation calculation(const GridCalculation& a, float x, float p,
                                            const GridCalculation& b, float y, float q) const;
};

[[nodiscard]] GridTrack mix_track(GridTrack a, GridTrack b, GridMix mix);
void mix_tracks(GridTemplate& result, const GridTemplate& a, const GridTemplate& b,
                GridMix mix, bool columns);
void mix_tolerance(GridTemplate& result, const GridTemplate& a, const GridTemplate& b, GridMix mix);

} // namespace cgpui::grid_detail
