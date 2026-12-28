#include "chart_internal.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace cgpui::charts::detail {
namespace {

// The shared column walker has separate stops for emoji modifiers.
// Neither the byte budget nor width fitting may strand a skin tone.
bool modifier_at(std::string_view text, std::size_t byte) {
  const auto cp = ::cgpui::detail::decode_codepoint(text, byte).value;
  return cp >= 0x1f3fb && cp <= 0x1f3ff;
}

// Only the painted prefix is bounded. Leave the source for accessibility
// and picking intact. One scalar of lookahead detects a cluster spanning
// the budget, including a base followed by arbitrarily many marks.
std::string_view first_line(std::string_view name) {
  constexpr std::size_t limit = 512;
  auto size = std::min(name.size(), limit + 4);
  while (size && size < name.size() && ::cgpui::detail::is_utf8_continuation(name[size])) --size;
  const auto head = name.substr(0, size);
  const auto line = head.substr(0, head.find_first_of("\r\n"));
  if (line.size() <= limit) return line;
  std::size_t end = 0, at = 0;
  while (at < line.size()) {
    at = ::cgpui::detail::next_grapheme_boundary(line, at);
    if (at > limit) break;
    if (!modifier_at(line, at)) end = at;
  }
  return line.substr(0, end);
}

TextMeasurement fit_name(std::string_view name, const FontDescriptor& font, float size,
                         DpiScale scale, float width) {
  const auto line = first_line(name);
  const auto measure = [&](std::string_view prefix) {
    std::string title(prefix);
    if (prefix.size() != name.size()) title += "…";
    return measure_text(title, font, size, scale);
  };
  auto text = measure(line);
  if (text.logical_size.width <= width) return text;
  // Reuse the discarded measurement's columns as a list of safe cuts.
  auto& columns = text.grapheme_columns;
  std::erase_if(columns, [&](const auto& c) {
    return c.byte_end >= line.size() || modifier_at(line, c.byte_end);
  });
  auto best = measure({});
  std::size_t lo = 0, hi = columns.size();
  while (lo < hi) {
    // Re-shape the candidate: joining and kerning may change at the cut.
    const auto mid = lo + (hi - lo) / 2;
    auto candidate = measure(line.substr(0, columns[mid].byte_end));
    if (candidate.logical_size.width <= width) {
      best = std::move(candidate);
      lo = mid + 1;
    } else hi = mid;
  }
  return best;
}

void paint_cell(PaintList& list, Rect row, Color color, TextMeasurement text) {
  // Guard against ink overhang and exceptionally wide fonts. A wrapped
  // second line must never appear behind the adjacent legend or value row.
  list.push_clip(row);
  row.size.width = std::max(row.size.width, text.logical_size.width + 1);
  list.fill_measured_text(row, color, std::move(text));
  list.pop_clip();
}

} // namespace

void paint_label(PaintList& list, Rect row, Color color, const FontDescriptor& font, float size,
                 std::string_view name, std::optional<std::size_t> index) {
  if (!index) {
    paint_cell(list, row, color, fit_name(name, font, size, list.scale(), row.size.width));
    return;
  }
  // Start a separate LTR paragraph for the ASCII index. A trailing RTL
  // letter or even an unterminated directional override stays in the name.
  auto number = measure_text("#" + std::to_string(*index), font, size, list.scale());
  Rect cell = row;
  cell.size.width = std::min(row.size.width, std::ceil(number.logical_size.width) + 2);
  cell.origin.x += row.size.width - cell.size.width;
  row.size.width -= cell.size.width + 8;
  if (row.size.width > 0)
    paint_cell(list, row, color, fit_name(name, font, size, list.scale(), row.size.width));
  paint_cell(list, cell, color, std::move(number));
}

} // namespace cgpui::charts::detail
