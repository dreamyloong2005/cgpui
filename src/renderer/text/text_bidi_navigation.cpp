#include "cgpui/renderer/text/text_bidi_navigation.hpp"
#include "cgpui/core/utf8.hpp"

#include "../../core/text_direction_controls_internal.hpp"
#include "text_bidi_internal.hpp"
#include "text_measurement_internal.hpp"
#include "text_visual_internal.hpp"
#include "text_visual_stops_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {
using enum TextCaretAffinity;

std::vector<detail::VisualSpan> paragraph_spans(std::span<const std::uint8_t> levels) {
  std::vector<detail::VisualSpan> spans;
  for (std::size_t first = 0; first < levels.size();) {
    auto end = first + 1;
    while (end < levels.size() && levels[end] == levels[first]) ++end;
    spans.push_back({first, end, levels[first]});
    first = end;
  }
  detail::reorder_visual_spans(spans);
  return spans;
}
} // namespace

std::optional<TextBidiNavigation> TextBidiNavigation::resolve(std::string_view paragraph) {
  const detail::BidiParagraph run{paragraph, TextShapingDirection::left_to_right};
  if (paragraph.empty() || paragraph.size() > max_paragraph_bytes || !detail::text_may_need_bidi(run) ||
      paragraph.find_first_of("\r\n") != paragraph.npos || !utf8::valid(paragraph)) return {};

  const auto ends = text_grapheme_ends(paragraph);
  const detail::BidiColumns logical{{}, ends};
  const auto spans = paragraph_spans(detail::bidi_levels(run, logical));
  TextBidiNavigation result;
  result.positions_.resize(paragraph.size() + 1);
  result.columns_.reserve(ends.size());
  result.stops_.reserve(ends.size() + spans.size());
  const auto record = [&](const detail::VisualStop& stop) {
    const auto byte = static_cast<std::uint32_t>(stop.first.byte_offset);
    result.stops_.push_back({byte, stop.first.affinity, stop.last.affinity});
    const auto index = static_cast<std::uint32_t>(result.stops_.size());
    result.positions_[byte][stop.first.affinity == upstream] = index;
    result.positions_[byte][stop.last.affinity == upstream] = index;
    return true;
  };
  detail::Coincident group;
  detail::visit_visual_indices(spans, [&](std::size_t i, bool rtl) {
    const auto begin = static_cast<std::uint32_t>(logical[i].byte_start);
    const auto end = static_cast<std::uint32_t>(logical[i].byte_end);
    result.columns_.push_back({rtl ? end : begin, rtl ? begin : end});
    const bool advances = !detail::text_direction_control(logical.base(paragraph, i));
    return group.column(begin, end, i, ends.size(), rtl, advances, record);
  });
  group.flush(record);
  // Only paragraph endpoints may alias a missing side. A horizontal
  // window boundary, even at the edge of a run, keeps both affinities.
  result.positions_.front()[1] = result.positions_.front()[0];
  result.positions_.back()[0] = result.positions_.back()[1];
  return result;
}

bool TextBidiNavigation::contains(std::size_t byte) const {
  return byte < positions_.size() && positions_[byte][0] != 0;
}

std::optional<TextVisualCaret> TextBidiNavigation::step(TextVisualCaret from, bool right) const {
  if (!contains(from.byte_offset) || (from.affinity != downstream && from.affinity != upstream)) return {};
  const auto index = positions_[from.byte_offset][from.affinity == upstream];
  if (right ? index >= stops_.size() : index <= 1) return {};
  const auto& stop = stops_[right ? index : index - 2];
  return TextVisualCaret{stop.byte, right ? stop.first : stop.last};
}

std::optional<TextVisualCaret> TextBidiNavigation::line_edge(bool right) const {
  if (stops_.empty()) return {};
  const auto& stop = right ? stops_.back() : stops_.front();
  return TextVisualCaret{stop.byte, right ? stop.last : stop.first};
}

std::optional<TextVisualCaret> TextBidiNavigation::selection_edge(
    std::size_t byte_start, std::size_t byte_end, bool right) const {
  if (byte_start >= byte_end) return {};
  // Use the selected columns, not just the two logical endpoints: a
  // nested level may own the outside edge of a discontiguous selection.
  for (std::size_t i = 0; i < columns_.size(); ++i) {
    const auto [a, b] = columns_[right ? columns_.size() - 1 - i : i];
    if (byte_start >= std::max(a, b) || byte_end <= std::min(a, b)) continue;
    return TextVisualCaret{right ? b : a, right != (a > b) ? upstream : downstream};
  }
  return {};
}

} // namespace cgpui
