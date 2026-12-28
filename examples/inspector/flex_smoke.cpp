#include "layout_smoke.hpp"

#include "cgpui/prelude.hpp"

#include <cmath>
#include <iostream>

namespace inspector {
using namespace cgpui;
namespace {
bool geometry(const FrameSample& frame, bool reverse) {
  if (frame.flex_samples_incomplete || frame.flexes.size() != 2 || !frame.grids.empty()) return false;
  const auto& outer = frame.flexes[0];
  const auto& inner = frame.flexes[1];
  if (outer.node >= frame.nodes.size() || inner.node >= frame.nodes.size() ||
      frame.nodes[outer.node].key != "flex" || frame.nodes[inner.node].key != "review" ||
      frame.nodes[inner.node].parent != outer.node || frame.nodes[inner.node].element_id ||
      !outer.horizontal || inner.horizontal || outer.main_reversed != reverse ||
      outer.cross_reversed != reverse || inner.main_reversed != reverse ||
      outer.lines.size() != 2 || inner.lines.size() != 1) return false;
  const auto& first = outer.lines[0];
  const auto& next = outer.lines[1];
  if (first.items.size() != 3 || next.items.size() != 3 || inner.lines[0].items.size() != 2) return false;
  const auto& draft = first.items[0];
  const auto& notes = next.items[2];
  // Resolve expected spacing from the window, not from the sampled boxes.
  const float room = frame.viewport.width - 24 - 2 * 10 - (96 + 108 + 112);
  const auto near = [](float a, float b) { return std::abs(a - b) < .01F; };
  return room > 4 && outer.gap == 10 && outer.line_gap == 12 &&
      draft.order == -1 && draft.auto_before && draft.auto_after && notes.order == 2 &&
      near(first.free_space, room) && near(first.auto_margin, room / 2) && first.spacing == 10 &&
      near(next.free_space, room - 4) && !next.auto_margin && near(next.spacing, 10 + (room - 4) / 2) &&
      near(draft.margin_before, room / 2) && near(draft.margin_after, room / 2) &&
      (first.bounds.origin.y > next.bounds.origin.y) == reverse &&
      (draft.bounds.origin.x > first.items[1].bounds.origin.x) == reverse;
}
} // namespace

bool LayoutSmoke::flex(bool reverse) const {
  if (!geometry(frame, reverse)) {
    std::cerr << "Flex layout mismatch reverse=" << reverse << " containers=" << frame.flexes.size() << '\n';
    return false;
  }
  const auto& outer = frame.flexes[0];
  const auto& inner = frame.flexes[1];
  // Right of the label and clear of the rounded border, including in a short nested tile.
  const auto check = [&](Rect bounds, Color color) {
    const Point point{bounds.origin.x + bounds.size.width - 10, bounds.origin.y + bounds.size.height * .65F};
    return matches(point, color, "Flex pixel mismatch at ");
  };
  const auto review = inner.lines[0].items[0].bounds;
  if (!check(outer.lines[0].items[0].bounds, rgb(49, 67, 104)) ||
      !check(outer.lines[1].items[2].bounds, rgb(82, 66, 128)) ||
      !check(review, rgb(29, 105, 105))) return false;
  return controls(outer.node, inner.node, review, "Item 2/2", "Item 1/2");
}
} // namespace inspector
