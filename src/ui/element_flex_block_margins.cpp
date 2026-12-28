#include "element_flex_normal_flow_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

float AdjoiningMargins::adjustment(float margin) {
  // The uncollapsed margin is already included in outer(box). Remove
  // only the part counted twice by an adjoining margin of the same sign.
  const auto overlap = margin > 0 ? std::min(positive, margin) : std::max(negative, margin);
  positive = std::max(positive, margin);
  negative = std::min(negative, margin);
  return -overlap;
}

float BlockFlow::join_margins(const Box& box, const Element& child) {
  const Axis block{vertical, from_right};
  const auto margin = sides(box.margin, block);
  cursor += adjoining.adjustment(margin.before);
  const auto* node = plain_block(&child);
  const auto& p = child.grid_placement();
  // No border, padding or line boxes separate these edges. A formatting
  // context (including an orthogonal block) prevents collapse through it.
  const bool parallel = !p.writing_mode || (*p.writing_mode != GridWritingMode::horizontal_tb) == vertical;
  if (extent(box.size, block) != 0 || !node || !node->children().empty() || !parallel ||
      node->style().overflow != Overflow::visible || p.scrollable_x.value_or(false) ||
      p.scrollable_y.value_or(false) || child.flex_item().containment.independent())
    adjoining = {};
  return adjoining.adjustment(margin.after);
}

} // namespace cgpui::flex_detail
