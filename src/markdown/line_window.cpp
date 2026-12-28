#include "line_window_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

LineWindow line_window(std::string_view line, std::size_t head, Crossings* spans, bool prefer_previous) {
  if (line.size() <= line_budget) return {0, line.size()};
  const auto target = std::min(head - std::min(head, line_budget / 2), line.size() - line_budget);
  if (cursor_restart(line, target) && cursor_restart(line, target + line_budget))
    return {target, target + line_budget};

  std::vector<std::size_t> offsets;
  index_near(line, 0, head, offsets, spans);
  auto begin = std::ranges::lower_bound(offsets, target);
  auto end = std::ranges::upper_bound(offsets, *begin + line_budget) - 1;
  // A caret on the trailing side of a split stop belongs to the previous
  // cluster. Don't let a competing cluster evict it. The default remains
  // the next cluster, so even a short letter between giant ones is visible.
  if (prefer_previous && *begin == head && begin != offsets.begin() && head - begin[-1] <= line_budget) {
    --begin;
    end = std::ranges::upper_bound(offsets, *begin + line_budget) - 1;
  } else if (*end == head && (!prefer_previous || *begin == head) &&
             end + 1 != offsets.end() && end[1] - head <= line_budget) {
    ++end;
    begin = std::ranges::lower_bound(offsets, *end - std::min(*end, line_budget));
  } else if (*begin == head && begin != offsets.begin() &&
             (*end == head ? head : begin[1]) - begin[-1] <= line_budget) {
    --begin;
    end = std::ranges::upper_bound(offsets, *begin + line_budget) - 1;
  }
  return {*begin, *end};
}

} // namespace cgpui::markdown::detail
