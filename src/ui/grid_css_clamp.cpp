#include "grid_css_clamp_internal.hpp"

#include <algorithm>

namespace cgpui::grid_css {
using grid_detail::MathOp;

MathValue clamp_result(Cursor& in, MathOp op, std::span<MathValue> args) {
  args.front().compare(in, op, args.subspan(1));
  return std::move(args.front());
}

MathSum clamp_result(Cursor& in, MathOp op, std::span<MathSum> args) {
  // Only numbers and absolute lengths are canonical at specified-value
  // time. Use the same NaN propagation and minimum priority as layout.
  auto& first = args.front();
  if ((first.number_only() || (first.simple() && first.terms.contains("px"))) &&
      std::ranges::all_of(args.subspan(1), [&](const auto& arg) {
        return arg.simple() && arg.terms.begin()->first == first.terms.begin()->first;
      })) {
    std::array<MathValue, 3> values;
    for (std::size_t i = 0; i < args.size(); ++i) values[i].constant = args[i].terms.begin()->second;
    first.terms.begin()->second = clamp_result(in, op, std::span(values).first(args.size())).constant;
    return std::move(first);
  }
  std::string call = op == MathOp::minimum ? "min(" : op == MathOp::maximum ? "max(" : "clamp(";
  call += first.text();
  for (const auto& arg : args.subspan(1)) call += ", " + arg.text();
  MathSum result;
  result.functions.push_back({call + ")", 1.F});
  return result;
}

} // namespace cgpui::grid_css
