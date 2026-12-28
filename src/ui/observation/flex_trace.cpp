#include "flex_trace_internal.hpp"

#include "../element_grid_flex_box_internal.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <utility>

namespace cgpui::detail {

FlexTrace::FlexTrace(const ObservationLimits& limits)
    : max_nodes_(limits.max_nodes), lines_left_(limits.max_nodes), items_left_(limits.max_flex_items) {}

void FlexTrace::discard(const Element* owner) {
  if (const auto old = pending_.find(owner); old != pending_.end()) {
    items_left_ += old->second.items;
    lines_left_ += old->second.lines;
    pending_.erase(old);
  }
}

bool FlexTrace::begin(const Element& owner, Rect content, bool horizontal, bool main_reversed,
                      bool cross_reversed, float gap, float line_gap, std::size_t lines, std::size_t items) {
  discard(&owner);
  // Empty containers and lines containing only collapsed struts must also
  // have a bound, independent of the number of visible items.
  if (pending_.size() >= max_nodes_ || items > items_left_ || lines > lines_left_) return false;
  FlexSample sample{0, content, horizontal, main_reversed, cross_reversed, gap, line_gap};
  sample.lines.reserve(lines);
  pending_.emplace(&owner, Entry{std::move(sample), lines, items});
  items_left_ -= items;
  lines_left_ -= lines;
  return true;
}

void FlexTrace::line(const Element& owner, Rect bounds, float free_space, float auto_margin, float spacing) {
  auto& entry = pending_.at(&owner);
  entry.sample.lines.push_back({bounds, free_space, auto_margin, spacing});
}

void FlexTrace::item(const Element& owner, Rect bounds, int order, float before, float after,
                     bool auto_before, bool auto_after) {
  auto& entry = pending_.at(&owner);
  entry.sample.lines.back().items.push_back({bounds, order, before, after, auto_before, auto_after});
  ++entry.recorded;
}

void FlexTrace::bind(const Element& owner, FrameSample& frame, std::size_t node) {
  const auto* flex = dynamic_cast<const FlexElement*>(&owner);
  if (!flex || !flex->css_style()) return;
  const auto it = pending_.find(&owner);
  // A Grid parent may expose a margin box in the node tree. The local
  // placement coordinates originate at the painted border, not the margin.
  const auto border = grid_detail::FlexBox::border(*flex);
  if (it == pending_.end() || !border || it->second.lines != it->second.sample.lines.size() ||
      it->second.items != it->second.recorded) {
    frame.flex_samples_incomplete = true;
    return;
  }
  const auto translate = [origin = border->origin](Rect& rect) {
    rect.origin.x += origin.x;
    rect.origin.y += origin.y;
  };
  auto& sample = it->second.sample;
  sample.node = node;
  translate(sample.content);
  for (auto& line : sample.lines) {
    translate(line.bounds);
    for (auto& item : line.items) translate(item.bounds);
  }
  frame.flexes.push_back(std::move(sample));
  pending_.erase(it);
}

} // namespace cgpui::detail
