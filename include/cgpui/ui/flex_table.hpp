#pragma once

#include "cgpui/core/pixel_scale.hpp"

namespace cgpui {

// Table hosts know the unbreakable size of their grid and the space used
// by captions. CSS width, height and flex-basis size the grid, but flex
// layout distributes the *wrapper*, including those captions (§4).
struct FlexTableMetrics {
  Size minimum; // Content sizes, excluding wrapper borders, padding and captions.
  Size maximum;
  Size captions; // Outer extent to add on the table's physical block axis.
};

class FlexTableMeasurement {
 public:
  virtual ~FlexTableMeasurement() = default;
  [[nodiscard]] virtual FlexTableMetrics flex_table_metrics(Size available, DpiScale scale) const = 0;
};

} // namespace cgpui
