#pragma once

#include "cgpui/ui/grid_template.hpp"
#include "grid_math_decimal_internal.hpp"

#include <span>

namespace cgpui::grid_detail {

struct AxisSpec;
class RepeatOrder;

class RepeatMeasure {
 public:
  RepeatMeasure(const AxisSpec& axis, std::span<const GridTrack> list,
                std::span<const GridRepeat> groups, const RepeatOrder& order);
  [[nodiscard]] int count(std::span<const GridTrack> pattern) const;

 private:
  const AxisSpec& axis_;
  Decimal remaining_;
  Decimal gutter_;
};

} // namespace cgpui::grid_detail
