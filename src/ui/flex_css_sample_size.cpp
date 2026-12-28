#include "flex_css_internal.hpp"
#include "grid_calculation_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::flex_css {
namespace {

float bounded(double value) {
  constexpr auto limit = std::numeric_limits<float>::max();
  return static_cast<float>(std::clamp<double>(value, -limit, limit));
}

// Never pick a percentage basis while sampling a keyframe. Compose the
// operands symbolically when either comparison still depends on layout.
FlexBasis combine(const FlexBasis& a, const FlexBasis& b, double t, bool sum) {
  auto value = b;
  value.percentage |= a.percentage;
  if (a.calculation || b.calculation) {
    using grid_detail::MathOp;
    grid_detail::Formula terms;
    terms.append(a.calculation, a.pixels, a.percent, a.percentage);
    if (!sum) terms.code.push_back({MathOp::scale, bounded(1 - t)});
    terms.append(b.calculation, b.pixels, b.percent, b.percentage);
    if (!sum) terms.code.push_back({MathOp::scale, bounded(t)});
    terms.code.push_back({MathOp::sum});
    value.calculation = std::move(terms).finish();
  } else {
    const auto mix = [=](double x, double y) { return bounded(sum ? x + y : std::lerp(x, y, t)); };
    value.pixels = mix(a.pixels, b.pixels);
    value.percent = mix(a.percent, b.percent);
  }
  return value;
}

FlexBasis length(std::string_view text) {
  return text == "normal" ? FlexBasis{} : read_basis(text);
}

std::string serialize(FlexBasis value, bool gap) {
  if (!value.function && value.kind != FlexBasisKind::length) {
    switch (value.kind) {
      case FlexBasisKind::content: return "content";
      case FlexBasisKind::stretch: return "stretch";
      case FlexBasisKind::fit_content: return "fit-content";
      case FlexBasisKind::max_content: return "max-content";
      case FlexBasisKind::min_content: return "min-content";
      default: return gap ? "normal" : "auto";
    }
  }
  if (value.pixels == 0 && value.percent < 0) value.percent = 0;
  auto result = value.calculation ? value.calculation.css() : value.percentage ?
      grid_css::size_text(GridTrack::percent(value.percent, value.pixels)) :
      number(std::max(0.F, value.pixels)) + "px";
  if (!value.function) return result;
  return (value.kind == FlexBasisKind::stretch ? "stretch(" : "fit-content(") + result + ")";
}

} // namespace

std::string sample_size(std::string_view underlying, std::string_view from, std::string_view to,
                        bool add_from, bool add_to, double t, bool gap) {
  const auto base = length(underlying);
  const auto compose = [&](std::string_view text, bool additive) {
    auto value = length(text);
    if (!additive || base.kind != FlexBasisKind::length || value.kind != FlexBasisKind::length)
      return value;
    return combine(base, value, 0, true);
  };
  const auto a = compose(from, add_from), b = compose(to, add_to);
  if (t != 0 && t != 1 && a.kind == b.kind &&
      (a.kind == FlexBasisKind::length || (a.function && b.function)))
    return serialize(combine(a, b, t, false), gap);
  return serialize(t < .5 ? a : b, gap);
}

} // namespace cgpui::flex_css
