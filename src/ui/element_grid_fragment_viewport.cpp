#include "element_grid_fragment_viewport_internal.hpp"
#include "element_grid_fragment_absolute_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

bool track_overflow(const FragmentSources& sources, const GridLayout& layout, float extent) {
  const auto& sizes = (sources.columns ? layout.columns : layout.rows).sizes;
  return !sizes.empty() && !sources.offsets.empty() &&
      (sources.offsets.front() < 0 || static_cast<float>(sources.offsets.back() + sizes.back()) > extent);
}

} // namespace

bool needs_fragment_viewport(const FragmentAxis& axis, const FragmentItem& item) {
  const auto& sources = *item.nested;
  const auto& grid = *item.grid;
  if (grid.children().empty()) return false; // Keep the leaf's own paint source.
  if (!sources.nested.empty() || !sources.anchors.empty() || grid.grid_template().containment.paint ||
      overflow_axes(grid, &grid.style()).clips() ||
      track_overflow(sources, sources.layout, axis.extent(item.bounds))) return true;
  // A fixed track can fit even though the item itself does not.
  for (const auto& child : grid.children()) {
    const auto bounds = child->layout_bounds();
    if (!bounds || axis.start(*bounds, item.bounds) < 0 ||
        axis.start(*bounds, item.bounds) + axis.extent(*bounds) > axis.extent(item.bounds)) return true;
  }
  return false;
}

// The last page may contain an item shifted back into view. Do not
// discard it at the padding edge before applying relative positioning.
double FragmentViewport::ceiling(const FragmentAxis& axis) const {
  if (!along) return axis.stop;
  return std::min(axis.stop, std::ceil((end + deferred) / axis.page) * axis.page);
}

Result<double> FragmentAxis::paginate(const GridElement& root, const FragmentSources& sources,
    const GridLayout& layout, double cursor, FragmentWriter& writer,
    std::span<const std::size_t> earliest) const {
  const auto axes = overflow_axes(root, &root.style());
  const bool paint = root.grid_template().containment.paint;
  const bool along = paint || (width ? axes.x : axes.y) != GridOverflow::visible;
  const bool across = paint || (width ? axes.y : axes.x) != GridOverflow::visible;
  const float used = extent(layout.content);
  const bool overrun = track_overflow(sources, layout, used);
  const auto within = std::fmod(cursor, page);
  if (layout.monolithic && within > 0 && static_cast<float>(within + used) > page) cursor += page - within;
  const bool rigid = sources.growable.size() == 1 && !sources.growable.front();
  const double limit = cursor + (overrun || rigid || layout.monolithic ? used : sources.limit);
  const auto& p = root.style().padding;
  const float leading = width ? (reversed ? p.right : p.left) : (reversed ? p.bottom : p.top);
  const float trailing = width ? (reversed ? p.left : p.right) : (reversed ? p.top : p.bottom);
  auto box = layout.content;
  if (!writer.path.empty()) {
    const auto origin = root.layout_bounds()->origin;
    box.origin.x += origin.x;
    box.origin.y += origin.y;
  }
  auto& flow = writer.flow;
  FragmentViewport viewport{cursor - leading + writer.shift, limit + trailing,
      width ? box.origin.y - p.top : box.origin.x - p.left,
      width ? box.size.height + p.top + p.bottom : box.size.width + p.left + p.right,
      flow.slices.size(), flow.background_fills.size(), along, across};
  // Break §2.1: the outer flow and parallel siblings keep their own
  // reach. Never let a forced cut in clipped overflow create a page.
  const auto old_pages = flow.page_count;
  const auto old_overflow = writer.overflow;
  auto end = paginate_tracks(root, sources, layout, cursor, writer, earliest, viewport);
  if (!end) return end;
  if (along || overrun) *end = std::min(*end, limit + viewport.deferred);
  if (writer.path.empty()) {
    flow.decoration_start = cursor + viewport.deferred;
    flow.decoration_end = std::min(*end, limit + viewport.deferred);
  }
  if (!sources.anchors.empty()) {
    auto axis = *this;
    axis.stop = viewport.ceiling(*this);
    const auto result = fragment_absolute(axis, root, sources, viewport, box,
                                          cursor + viewport.deferred, *end, writer);
    if (!result) return std::unexpected(result.error());
  }
  if (along) {
    viewport.start += viewport.deferred;
    viewport.end = *end + trailing + writer.shift;
    const double edge = *end + trailing;
    writer.overflow = std::max(old_overflow, std::min(edge, writer.overflow));
    const auto pages = static_cast<std::size_t>(std::ceil(std::clamp(edge / page, 0., 65536.)));
    flow.page_count = std::max(old_pages, std::min(pages, flow.page_count));
  }
  if (along || across) viewport.clip(*this, flow);
  return end;
}

} // namespace cgpui::grid_detail
