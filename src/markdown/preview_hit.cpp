#include "preview_hit_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

LabelHit label_hit(const Preview& row, std::string_view raw, std::size_t base,
                   std::size_t byte, bool left) {
  LabelHit hit{byte};
  if (row.destinations.empty()) return hit;
  // A click between [A](u)[B](v) lands on B. A drag ending here owns
  // only A; a drag starting here owns B. Ignore the trailing sentinel.
  const auto first = row.bytes.begin(), last = row.bytes.end() - 1;
  const auto edge = std::lower_bound(first, last, byte - base);
  const auto owner = [&](std::size_t offset) -> const PreviewDestination* {
    const auto it = std::ranges::upper_bound(row.destinations, offset, {}, &PreviewDestination::opener);
    if (it == row.destinations.begin() || offset >= it[-1].begin - 2) return nullptr;
    return &it[-1];
  };
  const auto* before = edge == first ? nullptr : owner(edge[-1]);
  const auto* after = edge == last ? nullptr : owner(*edge);
  const auto* link = left ? after : before;
  if (!link) {
    // A neighbouring selection must not steal an invisible bracket.
    if (left && before) hit.outside = std::max(byte, base + before->end + 1);
    if (!left && after) hit.outside = std::min(byte, base + after->opener);
    return hit;
  }
  const auto begin = std::lower_bound(first, last, link->label);
  const auto end = std::lower_bound(begin, last, link->begin - 2);
  const auto cursor = std::clamp(edge, begin, end);
  // Include a full label's markup in a larger selection. Stop before
  // a partial label rather than exposing its URL to a source splice.
  const bool past = left ? cursor != begin : cursor == end;
  return {base + (past ? link->end + 1 : link->opener), link, base,
          static_cast<std::size_t>(cursor - begin), {begin, end}, raw};
}

} // namespace cgpui::markdown::detail
