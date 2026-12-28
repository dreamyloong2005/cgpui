#include "element_grid_fragment_fill_internal.hpp"
#include "element_grid_fragment_position_internal.hpp"
#include "element_grid_fragment_viewport_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Result<double> slice_block(const FragmentAxis& axis, const FragmentItem& item, const StyledElement& block,
                           double position, FragmentWriter& writer, bool stretch, bool rigid) {
  const float used = item.bounds.size.height;
  const double limit = position + (rigid ? used : box_limit(block, false, item.size, used));
  const bool clip = block.flex_item().containment.paint ||
                    overflow_axes(block, &block.style()).y != GridOverflow::visible;
  auto& flow = writer.flow;
  const auto first = flow.slices.size();
  auto local = axis;
  FragmentViewport viewport{position + writer.shift, limit + writer.shift, 0, 0,
                            first, flow.background_fills.size(), clip, false};
  // Keep one look-ahead fragment for natural cut selection. A clip
  // must not turn the last visible line into a graphical page cut.
  if (clip) local.stop = std::min(axis.stop, (std::ceil(limit / axis.page) + 1) * axis.page);
  const auto end = stretch ? slice_stack(local, item, block, position, writer)
                           : local.slice(item, position, writer);
  if (!end) return end;
  if (clip) viewport.clip(axis, flow);

  // Break §§2.1, 5.4: account for consumed fragmentainer space once.
  // Map the joined decoration back to each continuous source, without
  // moving or clipping a visible overflowing descendant with it.
  if (*end > limit) {
    auto border = *border_bounds(block, true);
    border.size.height += static_cast<float>(limit - position) - used;
    for (auto i = first; i < flow.slices.size(); ++i) {
      auto& s = flow.slices[i];
      const auto dest = s.page_index * double(axis.page) + s.offset - writer.shift;
      const auto delta = s.clip.origin.y - item.bounds.origin.y - (dest - position);
      s.decoration_box = border;
      s.decoration_box->origin.y += static_cast<float>(delta);
    }
  }
  return clip ? std::min(limit, *end) : *end;
}

} // namespace cgpui::grid_detail
