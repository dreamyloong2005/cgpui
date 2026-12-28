#include "workspace_row_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

bool WorkspaceRow::keeps_window(std::size_t head, bool selecting, bool stationary, bool previous) const {
  const auto end = slice + raw.size();
  if (head < slice || head > end) return false;
  // Hold the slice fixed during a drag. A stationary byte alone is not
  // enough at a cut: its other affinity may require the hidden neighbour.
  if (selecting || (stationary && prefer_previous == previous)) return true;
  constexpr std::size_t margin = 256;
  return (!slice || head >= slice + margin) && (!more || head + margin <= end);
}

TextMeasurement WorkspaceRow::measure(bool rich, const WorkbenchTheme& theme, DpiScale scale) const {
  if (direction) return direction->measure(theme.font, 14, scale);
  return measure_rich_text(text(rich), runs(rich), theme.font, rich ? size : 14, scale);
}

std::span<const RichTextRun> WorkspaceRow::runs(bool rich) const {
  if (literal || (!rich && !preview.shared_code)) return {};
  return preview.runs;
}

std::string_view WorkspaceRow::text(bool rich) const {
  return rich && !literal ? preview.text : raw;
}

std::size_t WorkspaceRow::display(std::size_t byte, bool rich) const {
  const auto local_byte = std::min(raw.size(), byte > offset ? byte - offset : 0);
  if (!rich || literal) return local_byte;
  const auto it = std::ranges::lower_bound(preview.bytes, local_byte);
  return std::min(preview.text.size(), static_cast<std::size_t>(it - preview.bytes.begin()));
}

std::size_t WorkspaceRow::source(std::size_t byte, bool rich) const {
  return offset + (rich && !literal ? preview.bytes[std::min(byte, preview.text.size())] : std::min(byte, raw.size()));
}

std::size_t WorkspaceRow::column(std::size_t position) const {
  std::size_t col = 0;
  while (col + 1 < cells.size() && position > offset + preview.cells[col].pipe) ++col;
  return col;
}

// A rule is a horizontal stroke, not the three glyphs in its semantic
// label. Map its ASCII punctuation uniformly across the inner width.
std::size_t WorkspaceRow::in_cell(std::size_t column, std::size_t position) const {
  const auto& cell = preview.cells[column];
  const auto begin = preview.rule ? preview.bytes[cell.begin] : cell.begin;
  return std::clamp(position, begin, preview.rule ? cell.right : cell.end) - begin;
}

} // namespace cgpui::markdown::detail
