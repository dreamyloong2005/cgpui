#include "element_flex_block_intrinsic_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/flex_table.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

Box child_box(const Element& child, Size basis, LayoutInput input, bool vertical, float fit) {
  const auto* e = grid_detail::unwrap(&child);
  const auto* s = grid_detail::box_style(e);
  static const Style empty;
  const auto& style = s ? *s : empty;
  const auto line = vertical ? basis.height : basis.width;
  const auto w = dimension(child, style, {true}, basis.width, line);
  const auto h = dimension(child, style, {false}, basis.height, line);
  auto width = w.preferred, height = h.preferred;
  if (!width && std::isfinite(fit)) width = std::clamp(fit - w.inset, w.low, w.high);
  if (child.position() == Position::absolute) {
    const auto [inset, flags] = grid_detail::positioned_insets(child, basis);
    if (!width && std::isfinite(basis.width) && flags.left && flags.right)
      width = std::max(0.f, basis.width - inset.left - inset.right - w.margin.sum() - w.inset);
    if (!height && std::isfinite(basis.height) && flags.top && flags.bottom)
      height = std::max(0.f, basis.height - inset.top - inset.bottom - h.margin.sum() - h.inset);
  }
  const auto* image = dynamic_cast<const ImageElement*>(e);
  const bool transferred = !image && !width && height.has_value();
  const auto ratio = block_ratio(child, width, height);
  if (transferred && width) width = std::max(*width, ratio_width_floor(child, *height, input));
  if (const auto* block = plain_block(e)) {
    const Axis axis{!vertical};
    auto& line_size = vertical ? height : width;
    auto& block_size = vertical ? width : height;
    if (!line_size)
      line_size = block_line_size(*block, axis, vertical ? h : w, line, block_size.value_or(indefinite), input);
    if (!block_size) block_size = block_content(*block, {vertical}, *line_size, input).maximum;
  }
  input.constraints = {};
  const auto* flex = dynamic_cast<const FlexElement*>(e);
  if (flex && flex->css_style()) block_probe(input, *flex, basis, vertical, w, h);
  if (dynamic_cast<const GridIntrinsicMeasurement*>(e) && std::isfinite(line))
    (vertical ? input.constraints.max_size.height : input.constraints.max_size.width) = line;
  if (width) input.constraints.min_size.width = input.constraints.max_size.width = *width + w.inset;
  if (height) input.constraints.min_size.height = input.constraints.max_size.height = *height + h.inset;
  const auto natural = width && height ? Size{} : child.layout(input).size;
  // CSS Flex returns a border box. ImageElement counts margins but not borders.
  const auto measured = [&](const Dimension& d, Axis axis) {
    return extent(natural, axis) - d.inset - (flex && flex->css_style() ? 0 : d.margin.sum())
           + (image ? sides(style.border_width, axis).sum() : 0);
  };
  const float x = width.value_or(measured(w, {true})), y = height.value_or(measured(h, {false}));
  Size content{std::clamp(x, w.low, w.high), std::clamp(y, h.low, h.high)};
  if (image && child.flex_item().svg_no_ratio && !width && style.percentage_size.width) content.width = w.low;
  if (ratio.width > 0 && ratio.height > 0 && !w.preferred && !h.preferred) {
    // Opposing constraints can break a replaced descendant's natural ratio.
    const float q = ratio.width / ratio.height;
    const float low = std::max(w.low, h.low * q), high = std::min(w.high, h.high * q);
    if (low <= high) {
      content.width = std::clamp(x, low, high);
      content.height = content.width / q;
    }
  }
  Box box{{content.width + w.inset, content.height + h.inset},
          {h.margin.before, w.margin.after, h.margin.after, w.margin.before}, content};
  if (const auto* table = dynamic_cast<const FlexTableMeasurement*>(e);
      table && !vertical && !w.preferred && !std::isfinite(line)) {
    box.min_inline = std::clamp(table->flex_table_metrics(basis, input.scale).minimum.width,
                                w.low, w.high) + w.inset + w.margin.sum();
  }
  return box;
}

} // namespace cgpui::flex_detail
