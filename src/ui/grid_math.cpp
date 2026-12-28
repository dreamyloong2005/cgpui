#include "grid_math_internal.hpp"
#include "grid_math_value_internal.hpp"
#include "grid_css_steps_internal.hpp"
#include "grid_css_clamp_internal.hpp"
#include "grid_math_extrema_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::grid_css {
namespace {

using Value = MathValue;
using grid_detail::MathOp;

struct Expression {
  Cursor& in;
  bool length_context;
  Value function(int depth);
  Value sum(int depth);
  Value product(int depth);
  Value atom(int depth);
};

Value Expression::function(int depth) {
  if (depth > 64 || !in.at(Kind::function)) in.fail("expected a math function");
  const auto& name = in.next().text;
  if (equal(name, "sibling-index") || equal(name, "sibling-count")) {
    in.expect(')');
    return {static_cast<float>(equal(name, "sibling-index")
        ? in.context.sibling_index : in.context.sibling_count)};
  }
  if (equal(name, "clamp")) return read_clamp(in, [&] { return sum(depth); });
  if (equal(name, "min") || equal(name, "max"))
    return read_extremum(in, equal(name, "min"), [&] { return sum(depth); });
  const auto op = step_function(in, name);
  Value result = sum(depth);
  if (op != grid_detail::Step::none) {
    if (in.accept(',')) result.step(in, op, sum(depth));
    else if (op == grid_detail::Step::mod || op == grid_detail::Step::rem ||
             result.kind != Quantity::number) in.fail("missing step interval");
    else result.step(in, op, Value{1});
  } else if (equal(name, "abs") || equal(name, "sign")) {
    result.unary(equal(name, "abs") ? MathOp::absolute : MathOp::sign);
  } else if (equal(name, "hypot")) {
    std::vector<Value> rest;
    while (in.accept(',')) rest.push_back(sum(depth));
    result.hypotenuse(in, rest);
  } else if (!equal(name, "calc")) {
    in.fail("unsupported math function");
  }
  in.expect(')');
  return result;
}

Value Expression::atom(int depth) {
  if (depth > 64) in.fail("too many nested calculations");
  if (in.at(Kind::function)) return function(depth + 1);
  if (in.accept('(')) {
    auto value = sum(depth + 1);
    in.expect(')');
    return value;
  }
  if (in.at(Kind::number)) return {in.next().value};
  if (in.take("nan")) return {std::numeric_limits<float>::quiet_NaN()};
  if (in.at(Kind::percent)) {
    if (!length_context) return {in.next().value, 0, Quantity::raw_percent};
    return {0, in.next().value, Quantity::length, true};
  }
  if (!in.at(Kind::dimension)) in.fail("expected number or dimension");
  const float scale = px_per_unit(in);
  return {in.next().value * scale, 0, Quantity::length, false, true};
}

Value Expression::product(int depth) {
  auto value = atom(depth);
  for (;;) {
    const bool divide = in.accept('/');
    if (!divide && !in.accept('*')) break;
    auto rhs = atom(depth);
    if (!divide && rhs.kind != Quantity::number) std::swap(value, rhs);
    value.product(in, rhs, divide);
  }
  return value;
}

Value Expression::sum(int depth) {
  auto value = product(depth);
  for (;;) {
    const bool minus = in.accept('-');
    if (!minus && !in.accept('+')) break;
    const auto rhs = product(depth);
    if (value.kind != rhs.kind) in.fail("incompatible types in sum");
    value.add(rhs, minus);
  }
  value.check(in);
  return value;
}

} // namespace

Track math_length(Cursor& in, bool negative) {
  auto v = Expression{in, true}.function(0);
  if (v.kind != Quantity::length) in.fail("expected length or percentage");
  if (const auto percent = v.formula.percentage_step()) {
    v.percent = *percent;
    v.check(in);
    v.formula.code.clear();
  }
  if (std::isnan(v.constant) || std::isnan(v.percent))
    return v.has_percent && !v.has_pixels ? Track::percent(0) : Track::px(0);
  if (!v.has_percent) return Track::px(negative ? v.constant : std::max(0.0F, v.constant));
  // A pure percentage is a numeric root, so range checking applies now.
  // A mixed sum retains its pixel term even after cancellation (§10.13).
  if (v.formula.code.empty() && !v.has_pixels)
    return Track::percent(negative ? v.percent : std::max(0.0F, v.percent));
  auto track = Track::percent(v.percent, v.constant);
  if (v.has_pixels && !v.constant) v.emit();
  track.calculation = std::move(v.formula).finish();
  if (!negative && grid_detail::Formula::pure_percentage(track.calculation) &&
      track.calculation.resolve(100) < 0) return Track::percent(0);
  return track;
}

float math_number(Cursor& in) {
  const auto v = Expression{in, false}.function(0);
  if (v.kind != Quantity::number) in.fail("expected numeric expression");
  return std::isnan(v.constant) ? 0 : v.constant;
}

int math_integer(Cursor& in) {
  const auto rounded = std::floor(static_cast<double>(math_number(in)) + 0.5);
  return static_cast<int>(std::clamp<double>(rounded, std::numeric_limits<int>::min(),
                                            std::numeric_limits<int>::max()));
}

} // namespace cgpui::grid_css
