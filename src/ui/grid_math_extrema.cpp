#include "grid_math_extrema_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::grid_css {
namespace {

// CSS Values §10.10.1: combine comparable siblings at the position
// of the first one. Keep the relative order of unresolved expressions.
// Each valid operation has a single type, so only one group of known
// canonical values can occur. Do not discard a NaN inside a larger sum.
template<class T, class Project>
std::span<T> simplify(std::span<T> args, bool minimum, Project numeric) {
  float* best = nullptr;
  std::size_t count = 0;
  for (auto& value : args) {
    const auto* n = numeric(value);
    if (best && n) {
      if (std::isnan(*n)) *best = *n;
      else *best = minimum ? std::min(*best, *n) : std::max(*best, *n);
      continue;
    }
    auto& dest = args[count++];
    if (&value != &dest) dest = std::move(value);
    if (n) best = numeric(dest);
  }
  return args.first(count);
}

} // namespace

MathValue extremum(Cursor& in, bool minimum, std::span<MathValue> args) {
  // Type-check before reduction, including discarded operands.
  for (const auto& v : args)
    if (v.kind != args.front().kind) in.fail("incompatible math arguments");
  args = simplify(args, minimum, [](MathValue& v) {
    return !v.has_percent && v.formula.code.empty() ? &v.constant : nullptr;
  });
  const auto op = minimum ? grid_detail::MathOp::minimum : grid_detail::MathOp::maximum;
  args.front().compare(in, op, args.subspan(1));
  return std::move(args.front());
}

MathSum extremum(Cursor&, bool minimum, std::span<MathSum> args) {
  // The specified-value pass follows typed validation. Relative units
  // don't have a conversion context at this stage; leave them intact.
  args = simplify(args, minimum, [](MathSum& v) {
    return v.simple() && (v.number_only() || v.terms.contains("px"))
        ? &v.terms.begin()->second : nullptr;
  });
  if (args.size() == 1) return std::move(args.front());
  std::string call = minimum ? "min(" : "max(";
  call += args.front().text();
  for (const auto& arg : args.subspan(1)) call += ", " + arg.text();
  MathSum result;
  result.functions.push_back({call + ")", 1.F});
  return result;
}

} // namespace cgpui::grid_css
