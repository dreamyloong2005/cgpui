#include "text_bidi_shaping_internal.hpp"
#include "text_bidi_brackets_internal.hpp"
#include "text_measurement_internal.hpp"

namespace cgpui::detail {

std::vector<BidiShapeSpan> bidi_shape_spans(
    BidiParagraph paragraph, std::span<const TextGraphemeColumn> columns) {
  // Native shapers mirror when asked to shape RTL. A neutral symbol
  // cannot infer its direction from the fragment's font or script.
  if (!text_may_need_bidi(paragraph) || !needs_bidi_shaping(paragraph.text)) return {};
  std::vector<std::size_t> ends;
  if (columns.empty()) ends = text_grapheme_ends(paragraph.text);
  const BidiColumns bytes{columns, ends};
  const auto levels = bidi_levels(paragraph, bytes);
  std::vector<BidiShapeSpan> spans;
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const auto direction = levels[i] & 1 ? TextShapingDirection::right_to_left
                                        : TextShapingDirection::left_to_right;
    if (spans.empty() || spans.back().direction != direction)
      spans.push_back({bytes[i].byte_end, direction});
    else
      spans.back().byte_end = bytes[i].byte_end;
  }
  return spans;
}

} // namespace cgpui::detail
