#include "element_flex_css_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

float base_size(const Item& item, float available, float minimum, float content) {
  const auto& b = item.props.basis;
  const auto& m = item.main;
  const float edge = item.props.border_box ? m.inset - m.caption : 0;
  const float fill = available - m.margin.sum() - m.inset;
  const bool definite = std::isfinite(available);
  if (!definite && (b.percentage || b.percent != 0 || b.calculation)) return content;
  // CSS Values §10.12 clamps the resolved property to its allowed range.
  // §9.2 still permits a negative inner flex base in a border-box.
  const float length = std::max(0.f, b.calculation ? b.calculation.resolve(available)
      : b.pixels + (definite ? available * b.percent / 100 : 0));
  switch (b.kind) {
    case FlexBasisKind::length: return length - edge;
    case FlexBasisKind::min_content: return minimum;
    case FlexBasisKind::fit_content:
      return std::clamp(b.function ? length - m.margin.sum() - m.inset : fill,
                        minimum, std::max(minimum, content));
    case FlexBasisKind::stretch:
      if (b.function) return length - m.margin.sum() - m.inset;
      return definite ? fill : content;
    case FlexBasisKind::automatic: return m.preferred.value_or(content);
    default: return content;
  }
}

} // namespace cgpui::flex_detail
