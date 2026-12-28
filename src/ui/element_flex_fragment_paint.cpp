#include "cgpui/ui/flex_fragment_paint.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/paint.hpp"
#include "element_flex_axes_internal.hpp"
#include "element_flex_fragment_page_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace flex_detail {

float FragmentPage::length(Rect rect) const {
  return horizontal ? rect.size.width : rect.size.height;
}

Rect FragmentPage::slice(Rect box, float offset, float size) const {
  if (reverse) offset = length(box) - offset - size;
  if (horizontal) {
    box.origin.x += offset;
    box.size.width = size;
  } else {
    box.origin.y += offset;
    box.size.height = size;
  }
  return box;
}

void FragmentPage::push(PaintList& list, Rect source) const {
  const auto target = slice(area, 0, std::min(length(source), length(area)));
  list.push_clip(target);
  list.push_metadata({.transform=AffineTransform::translation(
      local && !horizontal ? 0 : target.origin.x-source.origin.x,
      local && horizontal ? 0 : target.origin.y-source.origin.y)});
}

FragmentPage FragmentPage::inside(Rect source, float inset) const {
  // Retain the inline viewport under the active parent translation.
  if (local) (horizontal ? source.origin.y : source.origin.x) = horizontal ? area.origin.y : area.origin.x;
  if (horizontal) source.size.height = area.size.height;
  else source.size.width = area.size.width;
  return {slice(source, inset, length(source)-inset), horizontal, reverse, true};
}

void FragmentPage::pop(PaintList& list) const {
  list.pop_metadata();
  list.pop_clip();
}

} // namespace flex_detail

Result<void> paint_flex_fragment(const FlexElement& root, PaintList& list, Rect sheet,
                                 float first, std::size_t index, GridFragmentainer host) {
  const auto* css = root.css_style();
  if (!css || !(sheet.size.width > 0 && sheet.size.height > 0) ||
      !std::isfinite(sheet.origin.x + sheet.size.width) ||
      !std::isfinite(sheet.origin.y + sheet.size.height))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid CSS Flex sheet"});
  const auto [main, cross] = flex_detail::axes(*css);
  const auto block = main.inline_axis ? cross : main;
  flex_detail::FragmentPage page{sheet, block.horizontal, block.reversed != block.flow_reversed};
  const auto extent = page.length(sheet);
  auto flow = flex_fragment_flow(root, extent, first, host);
  if (!flow) return std::unexpected(flow.error());
  if (index >= flow->page_count)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Flex page index out of range"});
  if (!index) page.area = page.slice(sheet, extent-first, first);
  if (flow->runs.size() > 1 || flow->runs.front().nested) {
    flex_detail::paint_parallel(root, list, page, *flow, index);
  } else {
    const auto source = flow->runs.front().fragments[index].clip;
    if (page.length(source) > 0) {
      page.push(list, source);
      root.paint(list);
      page.pop(list);
    }
  }
  return {};
}

} // namespace cgpui
