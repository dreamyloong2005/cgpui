#include "element_flex_gap_internal.hpp"
#include "element_flex_css_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {
namespace {

float gap(const FlexStyle& style, bool row, float basis) {
  // Only the cyclic percentage term vanishes in an intrinsic probe.
  // Evaluate the entire expression, including min/max and clamping.
  if (!std::isfinite(basis)) basis = 0;
  const auto& calc = row ? style.row_gap_calculation : style.column_gap_calculation;
  if (calc) return std::max(0.f, calc.resolve(basis));
  return std::max(0.f, row ? style.row_gap + basis * style.row_gap_percent / 100
                           : style.column_gap + basis * style.column_gap_percent / 100);
}

} // namespace

void resolve_gaps(Context& ctx, float inline_size, float block_size) {
  const auto row = gap(ctx.style, true, block_size);
  const auto column = gap(ctx.style, false, inline_size);
  ctx.gap = ctx.axes.main.inline_axis ? column : row;
  ctx.line_gap = ctx.axes.main.inline_axis ? row : column;
}

} // namespace cgpui::flex_detail
