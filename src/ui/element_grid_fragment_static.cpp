#include "element_grid_fragment_static_internal.hpp"
#include "element_grid_static_block_internal.hpp"
#include "element_grid_static_area_internal.hpp"
#include "element_stack_box_internal.hpp"

#include <algorithm>
#include <iterator>

namespace cgpui::grid_detail {

FragmentMarkers::FragmentMarkers(const FragmentSources& sources, const FragmentViewport& viewport,
                                 const FragmentWriter& output) : writer(output) {
  for (const auto& a : sources.anchors) {
    if (!a.block) continue;
    const auto flags = positioned_insets(*a.child, {}).set;
    if (!(sources.columns ? flags.left || flags.right : flags.top || flags.bottom))
      runs.try_emplace(a.index);
  }
  if (runs.empty()) return;
  // Index only this Grid's direct block runs. The vector can reallocate
  // as positioned fragments are appended, so never retain iterators.
  const auto depth = writer.path.size();
  const auto& slices = writer.flow.slices;
  for (auto i = viewport.first_slice; i < slices.size(); ++i) {
    const auto& s = slices[i];
    if (s.descendants.size() != depth) continue;
    auto run = runs.find(depth ? s.descendants.back() : s.child_index);
    if (run == runs.end()) continue;
    if (!run->second.count) run->second.first = i;
    ++run->second.count;
  }
}

float FragmentMarkers::position(const FragmentAxis& axis, const FragmentAnchor& anchor, Rect content,
                                double first, float size, float length, Edges limit) const {
  const auto& block = *anchor.block;
  auto frame = stack_box_content_rect(*block.layout_bounds(), block.style());
  frame.size.height = 0;
  if (anchor.previous) {
    const auto r = *anchor.previous->layout_bounds();
    frame.origin.y = r.origin.y + r.size.height + block.style().gap;
  }
  // Position §3.5.2: the zero-height static rectangle follows the
  // preceding in-flow block, even when a sibling forced a continuation.
  const float marker = axis.start(frame, content);
  double at = marker;
  const auto run = runs.at(anchor.index);
  if (run.count) {
    const auto begin = writer.flow.slices.begin() + run.first;
    const auto next = std::upper_bound(begin, begin + run.count, marker, [&](float y, const auto& part) {
      return y < axis.start(part.clip, content);
    });
    const auto& part = next == begin ? *begin : *std::prev(next);
    at += part.page_index * static_cast<double>(axis.page) + part.offset - writer.shift - first -
          axis.start(part.clip, content);
  }
  const float room = axis.extent(frame);
  const float low = static_cast<float>(axis.reversed ? size - at - room : at);
  const auto align = static_alignment(static_block_style(anchor.rtl), *anchor.child, axis.width);
  const PositionedAxis edge{false, false, axis.width && anchor.rtl, false, false, axis.width};
  const float position = edge.position(align, low, room, length, limit);
  return axis.reversed ? size - position - length : position;
}

} // namespace cgpui::grid_detail
