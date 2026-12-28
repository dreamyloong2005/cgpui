#include "element_flex_normal_flow_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

namespace {
// A plain block propagates an in-flow line. Floats and positioned siblings
// do not participate, even if they happen to be first or last in DOM order.
const Element* atomic_run(const StyledElement& host, bool last) {
  const auto& children = host.children();
  for (std::size_t i = 0; i < children.size(); ++i) {
    const auto& e = children[last ? children.size() - i - 1 : i];
    if (e->position() != Position::relative || floating(e->flex_item())) continue;
    if (e->flex_item().inline_block) return e.get();
    const auto* block = plain_block(e.get());
    return block ? atomic_run(*block, last) : nullptr;
  }
  return nullptr;
}
} // namespace

std::optional<float> atomic_baseline(const Item& item, const Context& ctx, Axis a, bool last, bool probe) {
  const auto* block = plain_block(item.node);
  const auto* run = block ? atomic_run(*block, last) : nullptr;
  if (!run) return {};
  // A size probe may have moved just the descendant back to (0,0).
  // Rebuild both origins in the same coordinate space before alignment.
  if (probe) {
    auto input = ctx.input;
    const auto size = physical(ctx.axes.main, item.main_size, item.cross_size);
    input.constraints = {size, size};
    if (!place_block(item, input, ctx, {})) return {};
  }
  const auto bounds = block->layout_bounds(), rect = run->layout_bounds();
  if (!bounds || !rect) return {};
  const auto& p = block->grid_placement();
  const bool sideways = p.text_orientation == GridTextOrientation::sideways;
  float value = a.horizontal ? rect->origin.x - bounds->origin.x + (sideways ? 0.f : rect->size.width / 2)
                             : rect->origin.y - bounds->origin.y + rect->size.height;
  if ((a.horizontal ? p.scrollable_x : p.scrollable_y).value_or(false))
    value = std::clamp(value, 0.f, extent(bounds->size, a));
  return value;
}

} // namespace cgpui::flex_detail
