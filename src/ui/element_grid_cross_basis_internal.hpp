#pragma once

#include "element_grid_internal.hpp"

namespace cgpui::grid_detail {

// §12.1: the first inline probe consults the opposite tracks' definite
// maxima. An area crossing even one indefinite track stays indefinite.
class CrossBasis {
 public:
  CrossBasis(Axis& axis, const AxisSpec& spec, bool enabled, bool fitted);
  [[nodiscard]] std::optional<float> area(Range range) const;
  [[nodiscard]] static bool final_estimate(const Axis& axis);
 private:
  const Axis* axis_ = nullptr;
};

} // namespace cgpui::grid_detail
