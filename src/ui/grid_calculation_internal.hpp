#pragma once

#include "cgpui/ui/grid_calculation.hpp"
#include "grid_math_steps_internal.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace cgpui::grid_detail {

// Postfix code: repeated sums and variadic comparisons do not recurse.
// Only dependent math allocates; linear terms stay in the track fields.
enum class MathOp { length, sum, difference, scale, minimum, maximum, clamp,
                    scalar, absolute, sign, product, step, hypotenuse, quotient };
struct MathTerm {
  MathOp op;
  float pixels = 0;
  float percent = 0;
  std::size_t arity = 0;
  bool percentage = false;
  bool explicit_pixels = false;
  Step step = Step::none;
};

struct Formula {
  std::vector<MathTerm> code;

  void append(const GridCalculation& calc, float px, float percent, bool percentage);
  [[nodiscard]] std::optional<float> percentage_step() const;
  [[nodiscard]] static bool pure_percentage(const GridCalculation& calc);
  [[nodiscard]] GridCalculation finish() &&;
  [[nodiscard]] static std::span<const MathTerm> terms(const GridCalculation& calc);
  [[nodiscard]] static Decimal hundredths(const GridCalculation& calc, float basis);
  [[nodiscard]] static bool zoom(GridCalculation& calc, float factor);
};

} // namespace cgpui::grid_detail
