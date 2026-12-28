#include "element_flex_normal_flow_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

bool floating(const FlexItem& item) { return item.float_left || item.float_right; }

Size outer(const Box& box) {
  return {box.size.width + box.margin.left + box.margin.right,
          box.size.height + box.margin.top + box.margin.bottom};
}

void BlockFlow::close_line() {
  cursor += line;
  run = line = 0;
}

void BlockFlow::finish() {
  close_line();
  cursor = std::max(cursor, bottom);
}

BlockFlow::Gap BlockFlow::gap(float y) const {
  Gap g;
  for (const auto& f : floats) {
    if (f.end <= y) continue;
    auto& taken = f.right ? g.right : g.left;
    taken = std::max(taken, f.edge);
    g.next = std::min(g.next, f.end);
  }
  return g;
}

Point BlockFlow::float_box(Size size, bool right) {
  auto g = gap(cursor);
  while (g.left + g.right + size.width > available && std::isfinite(g.next)) {
    cursor = g.next;
    g = gap(cursor);
  }
  const float edge = (right ? g.right : g.left) + size.width;
  floats.push_back({edge, cursor + size.height, right});
  bottom = std::max(bottom, cursor + size.height);
  widest = std::max(widest, g.left + g.right + size.width);
  return {right ? available - edge : g.left, cursor};
}

float BlockFlow::avoid_floats(Box& box, const Element& child, Size basis, LayoutInput input) {
  const auto& m = box.margin;
  float top = cursor + m.top;
  for (;;) {
    const auto g = gap(top);
    if (!std::isfinite(g.next)) return 0;
    const auto left = g.left > 0 ? std::max(0.f, g.left - m.left) : 0;
    const auto right = g.right > 0 ? std::max(0.f, g.right - m.right) : 0;
    const auto room = available - left - right - m.left - m.right;
    // Only an auto inline size may shrink. Resolve percentages against
    // the original containing block, never against the remaining strip.
    if (room > 0) {
      auto candidate = child_box(child, basis, input, false, room);
      if (candidate.size.width <= room) {
        box = candidate;
        return rtl ? right : left;
      }
    }
    top = g.next;
    cursor = top - m.top;
  }
}

Point BlockFlow::add(Box& box, const Element& child, Size basis, LayoutInput input) {
  const auto item = child.flex_item();
  const bool floated = floating(item), atomic = floated || item.inline_block;
  const bool unbroken = nowrap && item.inline_block && !floated;
  const auto& margin = box.margin;
  auto size = outer(box);
  if (!atomic || (!unbroken && run > 0 && run + (vertical ? size.height : size.width) > available)) close_line();
  if (atomic && !floated) adjoining = {};
  const float trailing = atomic ? 0 : join_margins(box, child);
  float start = 0;
  if (!vertical && std::isfinite(available)) {
    if (item.clear_both && !floats.empty() && (!atomic || floated)) {
      close_line();
      cursor = std::max(cursor, bottom - margin.top);
    }
    if (floated) {
      close_line();
      minimum = std::max(minimum, minimum_advance(child, box, size.width, false));
      return float_box(size, item.float_right);
    }
    if (!floats.empty() && cursor < bottom) {
      const auto* flex = dynamic_cast<const FlexElement*>(&child);
      if (!atomic && flex && flex->css_style()) {
        start = avoid_floats(box, child, basis, input);
        size = outer(box);
      } else finish();
    }
  }
  const auto w = vertical ? size.height : size.width;
  const auto h = vertical ? size.width : size.height;
  const Point pos = vertical ? Point{cursor, run} : Point{start + run, cursor};
  run += w;
  widest = std::max(widest, start + run);
  minimum = std::max(minimum, unbroken ? run : minimum_advance(child, box, w, vertical));
  // A negative outer block size moves the next sibling back. Only a
  // group of inline-level boxes advances by the tallest box in the run.
  line = atomic ? std::max(line, h) : h + trailing;
  if (!atomic) close_line();
  return pos;
}

} // namespace cgpui::flex_detail
