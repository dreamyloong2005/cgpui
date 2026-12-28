#pragma once

#include "grid_calculation_internal.hpp"

namespace cgpui::grid_css {

class Cursor;

// In a number context percentages have no length basis (grid-row:sign(-5%)).
enum class Quantity { number, length, raw_percent };

struct MathValue {
  float constant = 0;
  float percent = 0;
  Quantity kind = Quantity::number;
  bool has_percent = false;
  bool has_pixels = false;
  grid_detail::Formula formula;

  void scale(float factor, bool divide);
  void unary(grid_detail::MathOp op);
  void hypotenuse(Cursor& in, std::span<const MathValue> rest);
  void step(Cursor& in, grid_detail::Step op, const MathValue& interval);
  void product(Cursor& in, const MathValue& rhs, bool divide);
  void add(const MathValue& rhs, bool minus);
  void compare(Cursor& in, grid_detail::MathOp op, std::span<const MathValue> rest);
  void check(Cursor& in) const;
  void emit();
 private:
  void quotient(Cursor& in, const MathValue& rhs);
  void append(const MathValue& other);
};

} // namespace cgpui::grid_css
