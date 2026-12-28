#include "element_flex_block_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {
namespace {

// §9.2 step 3C: constrain space-dependent bases only during intrinsic sizing.
float intrinsic_base(const Item& item, bool maximum) {
  const auto& b = item.props.basis;
  const bool cyclic = !item.definite_main && (b.percentage || b.percent != 0 || b.calculation);
  const bool content = b.kind == FlexBasisKind::content ||
      (b.kind == FlexBasisKind::automatic && !item.main.preferred);
  // CSS Sizing: only the bare fit-content keyword uses the available space.
  const bool fit = b.kind == FlexBasisKind::fit_content && !b.function;
  const bool constrained = !maximum && (cyclic || fit || (content && plain_block(item.node)));
  return constrained ? std::min(item.min_content, item.lengths.base) : item.lengths.base;
}

// §9.9.3: clamp the inner contribution; add outer edges only when summing.
float contribution(const Item& item, float base, bool maximum) {
  const auto& l = item.lengths;
  if (!maximum && item.cyclic_image_min) return 0;
  float size = std::max(maximum ? item.max_content : item.min_content, item.main.preferred.value_or(0));
  if (l.grow == 0) size = std::min(size, base);
  if (l.shrink == 0) size = std::max(size, base);
  return std::clamp(size, l.minimum, l.maximum);
}

// Positive desired flex fractions are shared; deficits shrink individually.
float single_line(std::span<const Item> items, bool maximum) {
  float fraction = 0, sum = 0, factors = 0;
  for (const auto& item : items) {
    const auto& l = item.lengths;
    const float base = intrinsic_base(item, maximum);
    const float size = contribution(item, base, maximum);
    sum += size + l.outer_extra;
    factors += l.grow;
    const float delta = size - base;
    fraction = std::max(fraction, l.grow < 1 ? delta * l.grow : delta / l.grow);
  }
  if (fraction == 0) return sum;
  fraction /= std::min(1.f, factors);
  sum = 0;
  for (const auto& item : items) {
    const auto& l = item.lengths;
    const float target = intrinsic_base(item, maximum) + l.grow * fraction;
    sum += std::clamp(target, l.minimum, l.maximum) + l.outer_extra;
  }
  return sum;
}

} // namespace

float intrinsic_main(std::span<const Item> items, const Context& ctx, float available,
                     GridItemSizing keyword) {
  if (items.empty()) return 0;
  float low = 0;
  const bool wrap = ctx.style.wrap != FlexWrap::nowrap;
  const float gaps = ctx.gap * static_cast<float>(items.size() - 1);
  // For an auto block dimension a definite zero flex basis is not a cyclic 0%.
  if (!ctx.axes.main.inline_axis && keyword == GridItemSizing::automatic && !ctx.style.balance) {
    double size = gaps;
    for (const auto& item : items) size += static_cast<double>(item.lengths.hypothetical) + item.lengths.outer_extra;
    return std::max(0.f, static_cast<float>(size));
  }
  if (wrap) {
    for (const auto& item : items)
      low = std::max(low, contribution(item, intrinsic_base(item, false), false) + item.lengths.outer_extra);
  } else low = single_line(items, false) + gaps;
  if (keyword == GridItemSizing::min_content) return std::max(0.f, low);
  float high = single_line(items, true) + gaps;
  if (ctx.style.balance && wrap && ctx.style.line_count > 1) {
    auto trial = ctx;
    trial.content = physical(ctx.axes.main, indefinite, indefinite);
    high = wrapped_extent(items, trial);
  }
  if ((!ctx.style.inline_flex && keyword != GridItemSizing::fit_content) ||
      !ctx.axes.main.inline_axis || keyword == GridItemSizing::max_content)
    return std::max({0.f, low, high});
  return std::max(low, std::min(available, high));
}

} // namespace cgpui::flex_detail
