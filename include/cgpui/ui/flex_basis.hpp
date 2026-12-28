#pragma once

#include "cgpui/ui/grid_calculation.hpp"

namespace cgpui {

enum class FlexBasisKind {
  automatic, content, length, min_content, max_content, fit_content, stretch
};

// Percent is in hundredths (50 means 50%). Preserve percentage dependence
// even for 0% in an indefinite container. A nonlinear calculation replaces
// pixels + percent, and remains unresolved until the main size is definite.
struct FlexBasis {
  FlexBasisKind kind = FlexBasisKind::automatic;
  float pixels = 0;
  float percent = 0;
  bool percentage = false;
  bool function = false;
  GridCalculation calculation;
};

} // namespace cgpui
