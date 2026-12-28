#include "text_measurement_internal.hpp"
#include "text_bidi_internal.hpp"

#include <cstdint>

namespace cgpui {
namespace {

TextShapingDirection classify_text_bidi_direction(std::uint8_t level) {
  return (level & 1U) != 0
      ? TextShapingDirection::right_to_left
      : TextShapingDirection::left_to_right;
}

void append_text_bidi_run_span(
    std::vector<TextBidiRun>& runs,
    TextShapingDirection direction,
    std::uint8_t embedding_level,
    const TextGraphemeColumn& column) {
  if (runs.empty() || runs.back().direction != direction ||
      runs.back().embedding_level != embedding_level) {
    runs.push_back(TextBidiRun{
        .direction = direction,
        .embedding_level = embedding_level,
        .column_start = column.column_start,
        .column_end = column.column_start,
        .byte_start = column.byte_start,
        .byte_end = column.byte_start,
        .glyph_start = column.glyph_start,
        .glyph_end = column.glyph_start,
    });
  }

  TextBidiRun& run = runs.back();
  run.column_end = column.column_end;
  run.byte_end = column.byte_end;
  run.glyph_end = column.glyph_end;
  run.advance += column.advance;
  run.device_advance += column.device_advance;
}

} // namespace

std::vector<TextBidiRun> build_text_bidi_runs(
    const TextShapeRun& run,
    std::span<const TextGraphemeColumn> columns) {
  return build_text_bidi_runs(detail::bidi_levels({run.text, run.direction}, {columns, {}}), columns);
}

std::vector<TextBidiRun> build_text_bidi_runs(
    std::span<const std::uint8_t> levels, std::span<const TextGraphemeColumn> columns) {
  std::vector<TextBidiRun> bidi_runs;
  // Most labels and long source lines have one direction. Grow only at
  // direction changes rather than reserving a full run for every column.
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const std::uint8_t level = levels.empty() ? 0 : levels[i];
    append_text_bidi_run_span(bidi_runs, classify_text_bidi_direction(level), level, columns[i]);
  }
  return bidi_runs;
}

} // namespace cgpui
