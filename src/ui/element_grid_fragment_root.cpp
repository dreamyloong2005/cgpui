#include "element_grid_fragment_host_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

FragmentHost::FragmentHost(const GridElement& root, const GridLayout& layout,
                           GridFragmentContext context, FragmentAxis& axis) {
  const auto remaining = context.first_extent.value_or(context.page_extent);
  const double initial = remaining == context.page_extent ? 0 : axis.page - remaining;
  viewport = {initial, initial + context.clip_extent.value_or(0), 0, 0, 0, 0, context.clip_extent.has_value(), false};
  axis.stop = viewport.ceiling(axis);
  const auto border = border_bounds(root, false).value_or(layout.content);
  const auto size = axis.extent(border);
  const auto edges = std::max(0.F, size - axis.extent(layout.content));
  before = std::clamp(axis.start(layout.content, border), 0.F, edges);
  after = edges - before;
  // Avoid a decoration-only fragment when the complete single track
  // and its edges fit in a fresh fragmentainer.
  const auto& tracks = context.columns_axis ? layout.columns : layout.rows;
  const bool defer = edges && tracks.sizes.size() <= 1 && size <= axis.page && initial + size > axis.page;
  position = (defer ? axis.page : initial) + before;
}

Result<void> FragmentHost::finish(const FragmentAxis& axis, double content_end, FragmentWriter& writer) const {
  auto& flow = writer.flow;
  if (before) flow.decoration_start = position - before;
  flow.decoration_end += after;
  flow.content_extent = content_end + after - viewport.start;
  writer.overflow = std::max(writer.overflow, content_end + after);
  return limit(axis, writer);
}

} // namespace cgpui::grid_detail
