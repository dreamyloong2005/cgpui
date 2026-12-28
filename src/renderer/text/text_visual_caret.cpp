#include "text_visual_internal.hpp"
#include "text_visual_stops_internal.hpp"

namespace cgpui {
namespace {
using Caret = TextVisualCaret;
using Affinity = TextCaretAffinity;

std::optional<Caret> navigate(const TextMeasurement& m, std::size_t first, std::size_t end,
                              std::optional<Caret> from, bool right) {
  const auto& columns = m.grapheme_columns;
  if (first >= end || end > columns.size()) return {};
  if (from) {
    if (from->affinity != Affinity::downstream && from->affinity != Affinity::upstream) return {};
    if (from->byte_offset == columns[first].byte_start) from->affinity = Affinity::downstream;
    if (from->byte_offset == columns[end - 1].byte_end) from->affinity = Affinity::upstream;
  }
  std::optional<Caret> previous, result;
  bool found = false;
  const auto visit = [&](const detail::VisualStop& stop) {
    if (!from) {
      result = right ? stop.last : stop.first;
      return right;
    }
    if (found) {
      result = stop.first;
      return false;
    }
    if (stop.first == *from || stop.last == *from) {
      found = true;
      if (!right) result = previous;
      return right;
    }
    previous = stop.last;
    return true;
  };

  detail::Coincident group;
  float x = 0;
  detail::visit_visual_columns({m.shape_run, columns, m.bidi_runs}, first, end,
      [&](const TextGraphemeColumn& c, bool rtl) {
        const auto i = static_cast<std::size_t>(&c - columns.data()) - first;
        const auto next = x + c.advance;
        if (!group.column(c.byte_start, c.byte_end, i, end - first, rtl, next != x, visit)) return false;
        x = next;
        return true;
      });
  group.flush(visit);
  return result;
}
} // namespace

std::optional<TextVisualCaret> text_visual_step(const TextMeasurement& m, std::size_t first,
                                                std::size_t end, TextVisualCaret from, bool right) {
  return navigate(m, first, end, from, right);
}

std::optional<TextVisualCaret> text_visual_line_edge(const TextMeasurement& m, std::size_t first,
                                                     std::size_t end, bool right) {
  return navigate(m, first, end, {}, right);
}
} // namespace cgpui
