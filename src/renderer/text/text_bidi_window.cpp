#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/core/utf8.hpp"

#include "text_bidi_internal.hpp"
#include "text_measurement_internal.hpp"
#include "text_rich_joining_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {
using Direction = TextShapingDirection;

TextShapeRun shape_window(TextShapingRequest request, std::span<const TextGraphemeColumn> columns,
                          std::span<const std::uint8_t> levels) {
  if (request.backend.used == TextShapingBackend::deterministic_fallback)
    return shape_text_with_deterministic_fallback(std::move(request));
  const auto fallback = [&] {
    request.backend.used = TextShapingBackend::deterministic_fallback;
    request.backend.fallback_reason = TextShapingFallbackReason::shaping_failed;
    return shape_text_with_deterministic_fallback(std::move(request));
  };

  // Missing brackets and controls must not cause the native itemizer
  // to resolve this substring as an independent paragraph.
  std::optional<NativeShapeBuilder> builder;
  for (std::size_t first = 0; first < columns.size();) {
    const auto odd = levels[first] & 1;
    auto end = first + 1;
    while (end < levels.size() && (levels[end] & 1) == odd) ++end;
    const auto direction = odd ? Direction::right_to_left : Direction::left_to_right;
    if (!first && end == columns.size()) {
      request.direction = direction;
      request.fixed_direction = true;
      auto run = shape_text_with_selected_backend(std::move(request));
      run.direction = Direction::left_to_right; // Keep the paragraph base for soft wraps.
      return run;
    }
    if (!builder) builder.emplace(request, request.backend.used);
    const auto next = detail::append_rich_piece(*builder, request, request.font, columns, first, end, direction);
    if (!next) return fallback();
    first = *next;
  }
  float stop = 0;
  if (request.text.contains('\t')) {
    const auto tab = shape_text("\t", request.font, request.font_size, request.scale);
    if (tab.used_backend != request.backend.used) return fallback();
    stop = tab.total_advance;
  }
  return builder->finish(stop);
}
} // namespace

std::optional<TextBidiWindow> TextBidiWindow::resolve(
    std::string_view paragraph, std::size_t begin, std::size_t end) {
  if (paragraph.size() > max_paragraph_bytes || begin >= end || end > paragraph.size()) return {};
  const detail::BidiParagraph run{paragraph, Direction::left_to_right};
  if (!detail::text_may_need_bidi(run) || !utf8::valid(paragraph)) return {};
  // Resolve the whole paragraph before discarding its prefix and suffix.
  // Only offsets, not font requests, glyphs or text copies, span the row.
  const auto ends = text_grapheme_ends(paragraph);
  const auto first = std::ranges::upper_bound(ends, begin);
  const auto last = std::ranges::upper_bound(ends, end);
  if ((begin && (first == ends.begin() || first[-1] != begin)) ||
      last == ends.begin() || last[-1] != end) return {};
  const auto levels = detail::bidi_levels(run, {{}, ends});
  TextBidiWindow result;
  result.text_ = paragraph.substr(begin, end - begin);
  result.levels_.assign(levels.begin() + (first - ends.begin()), levels.begin() + (last - ends.begin()));
  return result;
}

TextMeasurement TextBidiWindow::measure(FontDescriptor font, float font_size, DpiScale scale) const {
  auto columns = segment_text_graphemes(text_);
  if (columns.empty() || columns.size() != levels_.size())
    return measure_text(text_, std::move(font), font_size, scale);
  auto run = shape_window({.text = text_, .font = std::move(font), .font_size = font_size,
                           .scale = scale, .backend = select_text_shaping_backend()}, columns, levels_);
  assign_text_grapheme_columns(run, columns);
  return measure_shaped_text(std::move(run), std::move(columns), levels_);
}

} // namespace cgpui
