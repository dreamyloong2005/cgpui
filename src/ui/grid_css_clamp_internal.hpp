#pragma once

#include "grid_css_internal.hpp"
#include "grid_css_math_sum_internal.hpp"
#include "grid_math_value_internal.hpp"

#include <array>
#include <utility>

namespace cgpui::grid_css {
MathValue clamp_result(Cursor& in, grid_detail::MathOp op, std::span<MathValue> args);
MathSum clamp_result(Cursor& in, grid_detail::MathOp op, std::span<MathSum> args);

// CSS Values §10.2: none is a complete bound, not a numeric keyword.
// Normalize before type checking so a missing bound supplies no unit,
// no synthetic infinity and no extra node in a deferred calculation.
template<class Read>
auto read_clamp(Cursor& in, Read read) {
  using Op = grid_detail::MathOp;
  std::array<decltype(read()), 3> args;
  std::size_t n = 0;
  const bool lower = !in.take("none");
  if (lower) args[n++] = read();
  in.expect(',');
  args[n++] = read();
  in.expect(',');
  const bool upper = !in.take("none");
  if (upper) args[n++] = read();
  in.expect(')');
  if (n == 1) return std::move(args.front());
  const auto op = !lower ? Op::minimum : !upper ? Op::maximum : Op::clamp;
  return clamp_result(in, op, std::span(args).first(n));
}

} // namespace cgpui::grid_css
