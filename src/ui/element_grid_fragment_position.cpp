#include "element_grid_fragment_position_internal.hpp"
#include "element_grid_fragment_fill_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Result<double> place_track(const FragmentAxis& axis, const GridElement& root,
    std::span<const FragmentItem> items, const FragmentSpans& spans, FragmentWriter& writer, bool growable) {
  FragmentFills fills{axis, writer};
  const auto last = spans.starts.size() - 1;
  const auto& tracks = spans.tracks;
  const bool whole = spans.overflows_column();
  const auto continuous_end = axis.advance(spans.starts.back(), whole ? axis.page : tracks.sizes[last]);
  double end = continuous_end;
  for (const auto& item : items) {
    const float size = item.size, delta = item.inset;
    const double cursor = spans.starts[item.first];
    const auto& element = *root.children()[item.index];
    if (element.grid_placement().sticky)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Sticky positioning needs a fragment scrollport"});
    // Break §§2.1, 5.5: relative shifts affect only destinations.
    // Excess ink runs in parallel and cannot move a following row.
    const float length = axis.extent(item.bounds);
    if (!(length >= 0 && std::isfinite(delta) && std::isfinite(length)))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Grid fragment allocation"});
    if (cursor + delta >= axis.stop) continue;
    const auto saved = writer.shift;
    writer.shift += item.shift;
    writer.path.push_back(item.index);
    double position = cursor + delta;
    const bool columns = axis.width == (root.grid_template().writing_mode == GridWritingMode::horizontal_tb);
    const bool stretch = !item.grid && !delta && length == size &&
        stretches(alignment(root.grid_template(), element, columns), &element, axis.width);
    const bool single = item.first == last && (item.nested || whole || (position >= axis.fragment_start &&
        static_cast<float>(std::fmod(position, axis.page) + length) <= axis.page));
    const auto first_slice = writer.flow.slices.size();
    const bool stack = single && !item.grid && item.nested;
    // Pre-existing overflow (e.g. a 200% child) is not break-induced
    // growth and must not feed back into its own percentage basis.
    const bool rigid = (stretch && !growable) || (stack && axis.extent(item.nested->layout.content) > length);
    auto item_end = stack ? slice_block(axis, item, static_cast<const StyledElement&>(element), position, writer, stretch, rigid)
                  : single ? axis.slice(item, cursor + delta, writer)
                           : spans.slice(axis, item, delta, stretch && item.first != last, position, writer);
    writer.path.pop_back();
    writer.shift = saved;
    if (!item_end) return std::unexpected(item_end.error());
    if (first_slice < writer.flow.slices.size() && !item.grid && root.grid_template().automatic_minimum)
      include_start_margin(axis, element, item, writer.flow.slices[first_slice]);
    if (stack || (growable && item.first == last && !item.grid))
      fills.record(element, item, first_slice, position, *item_end, stretch, rigid);
    if (!whole) writer.overflow = std::max(writer.overflow, *item_end);
    if (!rigid && item.nested && *item_end > end) {
      const auto& box = static_cast<const StyledElement&>(element);
      end = std::max(end, std::min(*item_end, position +
          box_limit(box, axis.width, size, axis.extent(item.bounds))));
    }
  }
  return fills.finish(end, continuous_end);
}

} // namespace cgpui::grid_detail
