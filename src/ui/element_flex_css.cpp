#include "element_flex_alignment_internal.hpp"
#include "element_flex_block_internal.hpp"
#include "element_flex_cyclic_internal.hpp"
#include "element_flex_gap_internal.hpp"
#include "element_flex_gutter_internal.hpp"
#include "element_flex_root_box_internal.hpp"
#include "text_style_inheritance.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::flex_detail {
namespace {

float constrain(float value, Dimension d, LayoutConstraints limits, Axis a) {
  const float low = std::max(0.f, extent(limits.min_size, a) - d.inset);
  const float high = std::max(low, extent(limits.max_size, a) - d.inset);
  return std::clamp(std::clamp(value, d.low, d.high), low, high);
}

float definite(Dimension d, LayoutConstraints limits, Axis a, bool block) {
  const auto limit = extent(limits.max_size, a);
  if (std::isfinite(limit) && extent(limits.min_size, a) == limit && (limit > 0 || block || !a.inline_axis))
    return std::max(0.f, limit - d.inset);
  if (d.preferred) return std::clamp(*d.preferred, d.low, d.high);
  if (d.keyword != GridItemSizing::automatic) return indefinite;
  if (block && a.inline_axis && std::isfinite(limit))
    return constrain(limit - d.inset - d.margin.sum(), d, limits, a);
  return indefinite;
}

} // namespace

LayoutOutput layout_css(const FlexElement& root, LayoutInput input, const Style& inherited,
                        Baselines& baselines, FragmentSlots& slots) {
  const auto [main, cross] = axes(*root.css_style());
  const auto override_style = grid_distribution(root, input.parent_tracks, main, cross);
  const auto& style = override_style ? *override_style : *root.css_style();
  auto [m, c, padding] = root_box(root, input, main, cross);
  const auto* ancestor = std::exchange(input.positioned_block, nullptr);
  input.parent_tracks = nullptr;
  std::optional<PlacementScope> placement;
  if (input.grid_observer || input.flex_observer) placement.emplace(root, input);
  auto limits = input.constraints;
  intrinsic_constraints(root, m, c, input, inherited);
  if (root.position() == Position::absolute) {
    const auto& set = root.grid_placement().explicit_insets;
    const auto stretch = [&](Dimension& d, Axis axis) {
      const auto length = extent(limits.max_size, axis);
      if (d.preferred || !std::isfinite(length)) return;
      if (axis.horizontal ? set.left && set.right : set.top && set.bottom)
        d.preferred = length - sides(root.inset(), axis).sum() - d.margin.sum() - d.inset;
    };
    stretch(m, main);
    stretch(c, cross);
  }
  float primary = definite(m, limits, main, !style.inline_flex);
  float secondary = definite(c, limits, cross, !style.inline_flex);
  const auto& ratio = root.grid_placement().aspect_ratio;
  if (ratio && ratio->width > 0 && ratio->height > 0) {
    const auto q = main.horizontal ? ratio->width / ratio->height : ratio->height / ratio->width;
    if (!std::isfinite(primary) && std::isfinite(secondary))
      primary = style.inline_flex && main.inline_axis ? std::clamp(secondary * q, m.low, m.high)
                                                      : constrain(secondary * q, m, limits, main);
    else if (std::isfinite(primary) && !std::isfinite(secondary))
      secondary = constrain(primary / q, c, limits, cross);
  }
  const auto gutters = root.flex_item().scrollbar_gutters;
  const auto gm = reserve_gutter(primary, m, main, gutters, limits);
  const auto gc = reserve_gutter(secondary, c, cross, gutters, limits);
  auto definite_size = physical(main, primary, secondary);
  if (std::exchange(input.indefinite_height, false)) definite_size.height = indefinite;
  if (std::exchange(input.indefinite_width, false)) definite_size.width = indefinite;
  Context ctx{input, style, {main, cross}, definite_size};
  if (placement) ctx.placement = &*placement;
  const auto block = main.inline_axis ? cross : main;
  const float block_size = extent(definite_size, block);
  resolve_gaps(ctx, main.inline_axis ? primary : secondary, block_size);
  const auto text = merge_inherited_text_style(inherited, root.box_style());
  std::vector<Item> items;
  items.reserve(root.children().size());
  for (const auto& child : root.children()) {
    child->inherit_text_style(text);
    if (child->position() == Position::relative) items.push_back(measure(*child, ctx));
  }
  std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
    return a.props.order < b.props.order;
  });
  const bool intrinsic_main = !std::isfinite(primary);
  if (intrinsic_main) {
    const auto available = extent(limits.max_size, main) - m.inset - m.margin.sum();
    const auto preferred = items.empty() && !main.inline_axis ? std::max(0.f, style.empty_line_height)
        : visible_intrinsic_main(items, ctx, available, m.keyword);
    primary = style.inline_flex && main.inline_axis ? std::clamp(preferred, m.low, m.high)
                                                   : constrain(preferred, m, limits, main);
    if (!main.inline_axis && style.wrap != FlexWrap::nowrap && preferred > primary) {
      ctx.content = physical(main, primary, secondary);
      primary = constrain(wrapped_extent(items, ctx), m, limits, main);
    }
  }
  ctx.content = physical(main, primary, secondary);
  // Freeze intrinsic inline size before resolving gaps and cyclic edges.
  if (main.inline_axis && !std::isfinite(extent(definite_size, main))) {
    resolve_cyclic_edges(items, ctx, primary, intrinsic_main);
    resolve_gaps(ctx, primary, block_size);
  }
  auto lines = sized_lines(items, ctx);
  if (!std::isfinite(secondary)) {
    float extent = lines.empty() ? (cross.inline_axis ? 0.f : std::max(0.f, style.empty_line_height))
                                 : ctx.line_gap * static_cast<float>(lines.size() - 1);
    for (const auto& line : lines) extent += line.cross;
    secondary = constrain(extent, c, limits, cross);
    ctx.content = physical(main, primary, secondary);
    // §9.9.2: freeze the tentative column width before resolving percentages.
    if (cross.inline_axis) {
      resolve_gaps(ctx, secondary, block_size);
      ctx.definite = physical(main, flex_detail::extent(ctx.definite, main), secondary);
      for (auto& item : items) item = measure(*item.node, ctx);
      lines = sized_lines(items, ctx);
    }
  }
  const auto outer = physical(main, primary + m.inset + gm, secondary + c.inset + gc);
  root.set_layout_bounds({{}, outer});
  establish_block(ctx, root, ancestor, padding);
  const auto origin = block.horizontal ? ctx.origin.x : ctx.origin.y;
  slots.extent = extent(ctx.content, block);
  slots.origin = block.reversed != block.flow_reversed ? extent(outer, block) - origin - slots.extent : origin;
  slots.items.clear();
  slots.items.reserve(items.size());
  ctx.fragments = &slots;
  if (placement) placement->restore(ctx.input);
  place_lines(root, items, lines, ctx);
  baselines = export_baselines(items, lines, ctx);
  for (const auto& child : root.children())
    if (child->position() != Position::relative) place_absolute(*child, ctx);
  return {.size = outer};
}
} // namespace cgpui::flex_detail
