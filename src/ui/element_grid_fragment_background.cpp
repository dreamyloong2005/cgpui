#include "cgpui/ui/grid_fragment_paint.hpp"
#include "element_grid_fragment_spans_internal.hpp"
#include "element_grid_visual_internal.hpp"
#include "ui_paint_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<void> paint_grid_fragment_background(const GridElement& root, const GridFragmentFlow& flow,
    GridFragmentContext context, std::size_t index, PaintList& list) {
  const auto border = grid_detail::border_bounds(root, false);
  if (!border || index >= flow.page_count || !(context.page_extent > 0) || !std::isfinite(context.page_extent))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Grid background page"});
  const auto& layout = flow.continuous;
  const bool width = context.columns_axis == (layout.writing_mode == GridWritingMode::horizontal_tb);
  const float page = std::max(1.F, context.page_extent);
  grid_detail::FragmentAxis axis{width, root.grid_template().axis_reversed(context.columns_axis), page,
                                 context.host, context.sequence};
  // CSS Break §5.4: decorate the joined box, not a fresh box per
  // page, nor the portion of a descendant that overflows this box.
  const double start = flow.decoration_start;
  const double size = flow.decoration_end - start;
  const double first = std::max(index * double(page), start);
  double last = std::min((index + 1) * double(page), start + size);
  if (context.clip_extent) {
    const auto remaining = context.first_extent.value_or(context.page_extent);
    const double initial = remaining == context.page_extent ? 0 : page - remaining;
    last = std::min(last, initial + *context.clip_extent);
  }
  if (!(last > first)) return {};
  const auto joined = fragment_interval(axis, *border, static_cast<float>(start), static_cast<float>(size));
  list.push_clip(fragment_interval(axis, joined, static_cast<float>(first - start), static_cast<float>(last - first)));
  list.push_metadata(paint_metadata_for_style(root.style()));
  paint_styled_box_base(list, joined, root.style());
  list.pop_metadata();
  list.pop_clip();
  return {};
}

} // namespace cgpui
