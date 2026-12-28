#pragma once

#include "cgpui/renderer/text/text_measurement.hpp"

#include <span>
#include <vector>

namespace cgpui {

// Segment once before choosing a rich font, then populate the same columns
// with the final advances. No second layout or per-glyph column array.
[[nodiscard]] std::vector<TextGraphemeColumn> segment_text_graphemes(std::string_view text);
[[nodiscard]] std::vector<std::size_t> text_grapheme_ends(std::string_view text);

[[nodiscard]] TextMeasurement measure_shaped_text(
    TextShapeRun&& shape_run, std::vector<TextGraphemeColumn>&& grapheme_columns,
    std::span<const std::uint8_t> resolved = {});

[[nodiscard]] std::vector<TextGraphemeColumn> build_text_grapheme_columns(
    const TextShapeRun& run);

// Populate an existing segmentation without transferring its storage.
void assign_text_grapheme_columns(const TextShapeRun& run, std::span<TextGraphemeColumn> columns);

[[nodiscard]] std::vector<TextBidiRun> build_text_bidi_runs(
    const TextShapeRun& run,
    std::span<const TextGraphemeColumn> columns);

[[nodiscard]] std::vector<TextBidiRun> build_text_bidi_runs(
    std::span<const std::uint8_t> levels, std::span<const TextGraphemeColumn> columns);

} // namespace cgpui
