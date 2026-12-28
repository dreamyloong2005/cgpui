#include "grid_math_hypot_internal.hpp"
#include "grid_math_value_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

void MathValue::hypotenuse(Cursor& in, std::span<const MathValue> rest) {
  // A single unit factors out of the norm. In particular, all the
  // lengths in a pure percentage vector have the same nonnegative basis.
  const auto linear = [](const MathValue& v) {
    return v.formula.code.empty() && !(v.has_percent && v.has_pixels);
  };
  bool fold = linear(*this);
  for (const auto& v : rest) {
    if (v.kind != kind) in.fail("incompatible hypot() arguments");
    fold &= linear(v) && has_percent == v.has_percent;
  }
  if (fold) {
    auto& result = has_percent ? percent : constant;
    const auto component = [&](const MathValue& v) { return has_percent ? v.percent : v.constant; };
    result = static_cast<float>(grid_detail::vector_length(rest, component, result));
    check(in);
    return;
  }
  emit();
  for (const auto& v : rest) append(v);
  formula.code.push_back({grid_detail::MathOp::hypotenuse, 0, 0, 1 + rest.size()});
  has_percent = true;
}

} // namespace cgpui::grid_css
