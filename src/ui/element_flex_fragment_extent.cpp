#include "element_flex_fragment_extent_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::flex_detail {
namespace {

struct FragmentExtent {
  bool horizontal, reverse;
  float start, box;
  FragmentMeasure measured;
  std::span<const std::size_t> children;
  bool include_box;

  // A stretched anonymous item can itself be smaller than its lines.
  // Fragment the visible in-flow continuation, not the scrollable overflow
  // of a positioned descendant or the contents of an inner clip.
  void visit(const Element& node, unsigned depth = 0) {
    const auto rect = node.layout_bounds();
    if (depth && (!rect || node.position() != Position::relative || node.flex_item().collapsed)) return;
    if (depth) {
      const auto delta = (horizontal ? rect->origin.x : rect->origin.y) - start;
      const auto size = horizontal ? rect->size.width : rect->size.height;
      const auto end = reverse ? box - delta : delta + size;
      if (!std::isfinite(end) || !(size >= 0)) measured.total = std::numeric_limits<float>::quiet_NaN();
      else measured.total = std::max(measured.total, end);
      // Only direct flex items count for deciding whether any item fits.
      if (depth == 1 && (!measured.first_item_end || end < *measured.first_item_end))
        measured.first_item_end = end;
    }
    const auto& p = node.grid_placement();
    const bool clips = (horizontal ? p.scrollable_x : p.scrollable_y).value_or(false) ||
                       node.flex_item().containment.paint;
    if (const auto* flex = dynamic_cast<const FlexElement*>(&node)) {
      const bool clipped = clips || flex->box_style().overflow == Overflow::hidden;
      // A clipped row still needs the selected item's in-bounds end.
      // Do not substitute the full row height for a shorter continuation.
      if (clipped && (depth || include_box || children.empty())) return;
      if (!depth && !children.empty()) {
        for (const auto i : children) visit(*flex->children()[i], 1);
        if (clipped) measured.total = std::min(measured.total, box);
      } else {
        for (const auto& child : flex->children()) visit(*child, depth+1);
      }
    } else if (const auto* block = dynamic_cast<const StyledElement*>(&node)) {
      if (clips || block->style().overflow == Overflow::hidden) return;
      for (const auto& child : block->children()) visit(*child, depth+1);
    }
  }
};

} // namespace

FragmentMeasure fragment_extent(const FlexElement& root, Rect bounds, bool horizontal, bool reverse,
                                std::span<const std::size_t> children, bool include_box) {
  const auto start = horizontal ? bounds.origin.x : bounds.origin.y;
  const auto box = horizontal ? bounds.size.width : bounds.size.height;
  FragmentExtent area{horizontal, reverse, start, box, {include_box ? box : 0.f, {}}, children, include_box};
  area.visit(root);
  return area.measured;
}

} // namespace cgpui::flex_detail
