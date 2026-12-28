#pragma once
#include "grid_math_decimal_internal.hpp"

namespace cgpui::grid_detail {

enum class Step : unsigned char { none, nearest, up, down, to_zero, mod, rem };

// The operands share a unit. This also works in hundredths of a pixel,
// before auto-repeat or layout rounds to the public track representation.
[[nodiscard]] Decimal stepped(Step op, Decimal a, Decimal b);
[[nodiscard]] double stepped(Step op, float a, float b);

} // namespace cgpui::grid_detail
