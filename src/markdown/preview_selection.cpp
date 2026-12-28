#include "preview_hit_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

bool label_drag(const LabelHit& press, const LabelHit& move,
                std::size_t& anchor, std::size_t& head) {
  const bool reverse = anchor > head;
  const auto& bytes = press.glyphs;
  const bool inside = press.index && press.index < bytes.size();
  const bool same = press.link && press.link == move.link;
  if (!inside && !same) {
    if (anchor == press.outside && head == move.outside) return false;
    anchor = press.outside;
    head = move.outside;
    return true;
  }

  // One source splice cannot start inside one link and end in
  // another. Keep the selection in the anchor's label in that case.
  const auto target = same ? move.index : reverse ? 0 : bytes.size();
  auto [a, b] = std::minmax({press.index, target});
  if (a == b) {
    // Only the synthetic [img] prefix was selected.
    anchor = head = press.base + press.link->opener;
    return true;
  }
  const auto continuous = bytes[b - 1] - bytes[a] + 1 == b - a;
  if (!continuous && !a && b == bytes.size()) {
    // Include all internal delimiters for a complete mixed-style label.
    anchor = press.base + press.link->label;
    head = press.base + press.link->begin - 2;
  } else {
    // For partial mixed-style labels stop at the first hidden delimiter
    // rather than deleting one half of a formatting pair.
    if (!continuous) {
      if (reverse) {
        a = b - 1;
        while (a && a > target && bytes[a - 1] + 1 == bytes[a]) --a;
      } else {
        b = a + 1;
        while (b < target && bytes[b - 1] + 1 == bytes[b]) ++b;
      }
    }
    auto from = bytes[a];
    if (from > press.link->label && press.raw[from - 1] == '\\' &&
        (!a || bytes[a - 1] + 1 < from)) --from;
    anchor = press.base + from;
    head = press.base + bytes[b - 1] + 1;
  }
  if (reverse) std::swap(anchor, head);
  return true;
}

} // namespace cgpui::markdown::detail
