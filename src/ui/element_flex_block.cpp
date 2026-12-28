#include "element_flex_normal_flow_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "cgpui/ui/grid_position_offsets.hpp"

#include <algorithm>
#include <cmath>
#include <typeinfo>

namespace cgpui::flex_detail {

const StyledElement* plain_block(const Element* e) {
  // Subclasses (including Grid) own their layout and intrinsic measurements.
  return e && typeid(*e) == typeid(StyledElement) ? static_cast<const StyledElement*>(e) : nullptr;
}

namespace {

bool vertical_writing(const Element& block) {
  const auto& mode = block.grid_placement().writing_mode;
  return mode && *mode != GridWritingMode::horizontal_tb;
}

BlockFlow block_flow(const StyledElement& block, float available) {
  const auto& p = block.grid_placement();
  const auto mode = p.writing_mode.value_or(GridWritingMode::horizontal_tb);
  const bool reverse = grid_inline_reversed(mode, p.text_orientation.value_or(GridTextOrientation::mixed),
                                            p.rtl.value_or(false));
  return {vertical_writing(block), block.flex_item().nowrap, reverse, available, grid_block_reversed(mode)};
}

} // namespace

Content block_content(const StyledElement& block, Axis axis, float other, LayoutInput input) {
  const bool vertical = vertical_writing(block);
  const auto basis = physical(axis, indefinite, other);
  const float available = vertical ? basis.height : basis.width;
  auto flow = block_flow(block, available);
  for (const auto& child : block.children()) {
    if (child->position() != Position::relative) continue;
    auto box = child_box(*child, basis, input, vertical);
    flow.add(box, *child, basis, input);
  }
  flow.finish();
  return axis.horizontal != vertical ? Content{flow.minimum, flow.widest, true}
                                     : Content{flow.cursor, flow.cursor};
}

static void contents(const StyledElement* block, LayoutInput input, Size content, Size basis, float edge,
                     float quirks_height, ContainingBlock cb) {
  const auto& style = block->style();
  const bool vertical = vertical_writing(*block);
  const float line = vertical ? content.height : content.width;
  cb.inline_basis = line;
  auto padding = style.padding;
  grid_detail::resolve_edges(padding, block->grid_placement().padding, {edge, edge}, false);
  block->set_layout_bounds({{}, input.constraints.max_size});
  BlockClip::placed(*block);
  auto flow = block_flow(*block, line);
  for (const auto& child : block->children()) {
    const bool detached = child->position() == Position::absolute;
    Size containing = detached && cb.area ? cb.area->size : basis;
    const auto* nested = plain_block(child.get());
    if (!vertical && nested && nested->style().percentage_size.height && !std::isfinite(basis.height) &&
        child->position() == Position::relative)
      containing.height = quirks_height;
    auto box = child_box(*child, containing, input, vertical);
    const auto pos = child->position() == Position::relative
        ? flow.add(box, *child, containing, input)
        : Point{};
    const auto shift = child->position() == Position::relative
        ? grid_relative_offset(*child, basis) : Point{};
    const bool flip = flow.rtl && !floating(child->flex_item()) && child->position() == Position::relative;
    const bool right = vertical ? flow.from_right : flip;
    const float x = right ? content.width - pos.x - outer(box).width : pos.x;
    const float y = vertical && flip ? content.height - pos.y - outer(box).height : pos.y;
    Point here{x + padding.left + style.border_width.left + box.margin.left + shift.x,
               y + padding.top + style.border_width.top + box.margin.top + shift.y};
    if (detached) here = positioned_origin(*child, box, cb.area.value_or(Rect{{}, input.constraints.max_size}), here);
    auto final_input = input;
    final_input.constraints = {box.size, box.size};
    if (nested) {
      auto next = box.content;
      auto fallback = quirks_height;
      // A quirks height fallback only applies to percentages, never stretch.
      if (!vertical && !vertical_writing(*nested)) {
        const auto d = dimension(*child, nested->style(), {false}, containing.height, line);
        if (!d.preferred) next.height = indefinite;
        else if (std::isfinite(fallback)) fallback = next.height;
        const auto props = child->flex_item();
        if (child->position() != Position::relative || floating(props) || props.inline_block) fallback = indefinite;
      }
      contents(nested, final_input, box.content, next, line, fallback,
               descendant_area(*nested, nested->style(), {here, box.size}, cb));
    } else layout_descendant(*child, final_input, here, cb);
    child->place_layout({here, box.size});
  }
}

bool place_block(const Item& item, LayoutInput input, const Context& ctx, Point origin) {
  const auto* block = plain_block(item.node);
  if (!block || block->children().empty()) return false;
  const auto main = ctx.axes.main;
  const auto content = block_client(item, main);
  auto basis = content;
  const bool vertical = vertical_writing(*block);
  if (!item.definite_main && main.horizontal == vertical)
    (main.horizontal ? basis.width : basis.height) = indefinite;
  const auto& m = item.cross.margin;
  if (!item.cross.preferred && (item.align != FlexAlign::stretch || m.auto_before || m.auto_after)
      && main.horizontal != vertical)
    (main.horizontal ? basis.height : basis.width) = indefinite;
  const float fallback = item.props.quirks_percentage_height ? basis.height : indefinite;
  contents(block, input, content, basis, extent(ctx.content, main.inline_axis ? main : ctx.axes.cross), fallback,
           descendant_area(*block, block->style(), {origin, input.constraints.max_size}, current_block(ctx)));
  return true;
}

} // namespace cgpui::flex_detail
