#include "element_grid_fragment_absolute_internal.hpp"
#include "element_grid_alignment_internal.hpp"
#include "element_grid_absolute_size_internal.hpp"
#include "element_grid_fragment_static_internal.hpp"
#include "element_grid_static_area_internal.hpp"
#include "element_grid_static_block_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// Re-apply alignment only on the fragmented axis. The source rectangle
// stays in the continuous tree, even when a preceding row grew or moved.
PositionedDestination positioned_destination(const FragmentAxis& axis, const GridElement& root,
    const FragmentAnchor& anchor, const FragmentViewport& viewport, Rect content, double first, double end,
    const FragmentMarkers& markers) {
  const auto& child = *anchor.child;
  const auto& p = child.grid_placement();
  const auto& t = root.grid_template();
  const auto& tracks = viewport.tracks;
  const auto bounds = *child.layout_bounds();
  const bool width = axis.width, reverse = axis.reversed;
  const bool columns = width == (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto& pad = root.style().padding;
  const float low = width ? pad.left : pad.top, high = width ? pad.right : pad.bottom;
  const float size = static_cast<float>(end - first);
  float length = axis.extent(bounds);
  const Edges limit{-low, size + high};
  if (tracks.empty() || p.external_containing_block)
    return {first + axis.start(bounds, content), length};
  const int count = static_cast<int>(tracks.size());
  const auto start = anchor.from < 0 ? first - (reverse ? high : low) :
      anchor.from == count ? tracks.back().second : tracks.at(anchor.from).first;
  const auto stop = anchor.to < 0 ? end + (reverse ? low : high) :
      anchor.to == 0 ? tracks.front().first : tracks.at(anchor.to - 1).second;
  const float area = static_cast<float>(std::max(0., stop - start));
  const float origin = static_cast<float>(start - first);
  auto basis = content.size;
  (width ? basis.width : basis.height) = area;
  const auto [inset, flags] = positioned_insets(child, basis);
  const float before = width ? inset.left : inset.top;
  const float after = width ? inset.right : inset.bottom;
  const auto& m = p.auto_margins;
  PositionedAxis placement{width ? flags.left : flags.top, width ? flags.right : flags.bottom, reverse,
      width ? m.left : m.top, width ? m.right : m.bottom, columns};
  StaticAnchor source;
  if (anchor.block) {
    source.block_width = anchor.block->layout_bounds()->size.width;
    source.block_rtl = anchor.rtl;
    source.cb_rtl = t.used_rtl();
  }
  const auto align = !placement.low_set && !placement.high_set ? static_alignment(t, child, columns)
      : source.inset_alignment(positioned_fallback(columns ? p.justify_self : p.align_self), t, child, columns);
  const float room = area - before - after;
  if (t.automatic_minimum)
    length = empty_positioned_size(child, basis, width, align, placement.low_set && placement.high_set,
                                   room).value_or(length);
  if (anchor.block && !placement.low_set && !placement.high_set)
    return {first + markers.position(axis, anchor, content, first, size, length, limit), length};
  const auto pos = placement.position(align, (reverse ? size - origin - area : origin) + before,
      room, length, limit, columns ? p.unsafe_justify_self : p.unsafe_align_self);
  return {first + (reverse ? size - pos - length : pos), length};
}

} // namespace cgpui::grid_detail
