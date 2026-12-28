#include "element_grid_layout_internal.hpp"
#include "element_grid_position_internal.hpp"

namespace cgpui::grid_detail {

// Preserve signed subgrid edges even when the used breadth is zero.
// §7.1/§11.5: the sole explicit line of an empty axis is at content start.
Edges positioned_edges(const GridAxisPlacement& p, const std::string& area,
    const AxisSpec& spec, std::span<const double> offsets, std::span<const float> sizes,
    int before, Edges padding, float scroll_extent, std::span<const Sizing> sizing) {
  const int count = static_cast<int>(sizes.size());
  const auto [from, to] = positioned_lines(p, area, spec, count, before, sizing);
  if (from >= 0) {
    // §10.1: only a trailing auto on a real start extends to reachable overflow.
    if (scroll_extent > padding.end - padding.start) padding.end = padding.start + scroll_extent;
    // §11.1: collapsed gutters coincide. Starts use the far edge of
    // the shared gutter; ends stay on its near edge unless the entire
    // span collapsed, in which case its breadth must remain zero.
    padding.start = !count ? 0 : static_cast<float>(
        from == count ? offsets.back() + sizes.back() : offsets[from]);
    if (to >= 0 && to <= from) return {padding.start, padding.start};
  }
  if (to >= 0)
    padding.end = !count ? 0 : static_cast<float>(
        to == 0 ? offsets.front() : offsets[to - 1] + sizes[to - 1]);
  return padding;
}

} // namespace cgpui::grid_detail
