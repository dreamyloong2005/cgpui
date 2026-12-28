#include "text_measurement_internal.hpp"
#include "text_grapheme_cursor_internal.hpp"

#include "text_shaping_native_internal.hpp"
#include "../../core/text_breaks_internal.hpp"
#include "../../core/text_direction_controls_internal.hpp"
#include "../../core/text_marks_internal.hpp"
#include "../../core/text_prepend_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace cgpui {
namespace {

constexpr std::size_t unset_glyph = std::numeric_limits<std::size_t>::max();

struct ShapedCluster {
  std::size_t byte_start = 0;
  std::size_t byte_end = 0;
  std::size_t glyph_start = 0;
  std::size_t glyph_end = 0;
  float advance = 0.0F;
};

bool is_text_measurement_variation_selector(std::uint32_t value) {
  return (value >= 0xFE00U && value <= 0xFE0FU) ||
      (value >= 0xE0100U && value <= 0xE01EFU);
}

bool is_text_measurement_regional_indicator(std::uint32_t value) {
  return value >= 0x1F1E6U && value <= 0x1F1FFU;
}

constexpr char32_t joiner = 0x200d;

bool text_measurement_is_crlf_pair(char32_t previous, char32_t current) {
  return previous == U'\r' && current == U'\n';
}

bool text_grapheme_column_includes_codepoint(
    std::uint32_t codepoint,
    bool follows_zero_width_joiner,
    std::size_t regional_indicator_count) {
  return detail::text_combining_mark(codepoint) ||
      is_text_measurement_variation_selector(codepoint) ||
      codepoint == joiner || follows_zero_width_joiner ||
      (regional_indicator_count == 1U && is_text_measurement_regional_indicator(codepoint));
}

} // namespace

bool detail::GraphemeCursor::starts_column(char32_t codepoint) {
  const bool hard = detail::text_hard_break(previous) || detail::text_hard_break(codepoint) ||
                    detail::text_direction_control(previous) || detail::text_direction_control(codepoint);
  const bool extends = !first && (hard ? text_measurement_is_crlf_pair(previous, codepoint)
      : (text_prepend(previous) && !stops_prepend(codepoint)) ||
        text_grapheme_column_includes_codepoint(codepoint, follows_joiner, regional_count));
  if (!extends || text_prepend(codepoint)) regional_count = 0;
  // Consumed joiners do not start a chain or indicators a flag pair.
  if (!follows_joiner && is_text_measurement_regional_indicator(codepoint)) ++regional_count;
  follows_joiner = !follows_joiner && codepoint == joiner;
  previous = codepoint;
  first = false;
  return !extends;
}

namespace {
template<class Emit>
void visit_graphemes(std::string_view text, Emit emit) {
  std::size_t start = 0, offset = 0;
  detail::GraphemeCursor cursor;
  while (offset < text.size()) {
    std::size_t length = 0;
    if (cursor.starts_column(text_shaping_decode_utf8(text, offset, &length)) && offset) {
      emit(start, offset);
      start = offset;
    }
    offset += length;
  }
  if (offset) emit(start, offset);
}
} // namespace

std::vector<std::size_t> text_grapheme_ends(std::string_view text) {
  std::vector<std::size_t> ends;
  visit_graphemes(text, [&](std::size_t, std::size_t end) { ends.push_back(end); });
  return ends;
}

std::vector<TextGraphemeColumn> segment_text_graphemes(std::string_view text) {
  std::vector<TextGraphemeColumn> columns;
  columns.reserve(text.size());
  visit_graphemes(text, [&](std::size_t start, std::size_t end) {
    const auto i = columns.size();
    columns.push_back({i, i + 1, start, end, unset_glyph, unset_glyph});
  });
  return columns;
}

namespace {
// Glyphs sharing an offset form one cluster. Consume it immediately:
// no second glyph-sized allocation on every measurement of a cached run.
ShapedCluster next_cluster(const TextShapeRun& run, std::size_t start) {
  const auto& first = run.glyphs[start];
  ShapedCluster cluster{
      .byte_start = first.byte_offset,
      .byte_end = std::min(first.byte_offset + first.byte_length, run.text.size()),
      .glyph_start = start,
      .glyph_end = start + 1,
      .advance = first.advance,
  };
  while (cluster.glyph_end < run.glyphs.size()) {
    const auto& glyph = run.glyphs[cluster.glyph_end];
    if (glyph.byte_offset != cluster.byte_start) break;
    const auto end = std::min(glyph.byte_offset + glyph.byte_length, run.text.size());
    cluster.byte_end = std::max(cluster.byte_end, end);
    cluster.advance += glyph.advance;
    ++cluster.glyph_end;
  }
  return cluster;
}

void assign_cluster(
    std::span<TextGraphemeColumn> columns,
    std::size_t first,
    std::size_t last,
    const ShapedCluster& cluster,
    float scale) {
  // A ligature covering several graphemes divides its advance evenly so
  // carets and hit tests can land inside it. The first grapheme owns the
  // glyphs; the rest get an empty range after them.
  const float share = cluster.advance / static_cast<float>(last - first);
  for (std::size_t index = first; index < last; ++index) {
    TextGraphemeColumn& column = columns[index];
    column.advance += share;
    column.device_advance += share * scale;
    if (index == first) {
      if (column.glyph_start == unset_glyph) {
        column.glyph_start = cluster.glyph_start;
      }
      column.glyph_end = cluster.glyph_end;
    } else if (column.glyph_start == unset_glyph) {
      column.glyph_start = cluster.glyph_end;
      column.glyph_end = cluster.glyph_end;
    }
  }
}

} // namespace

std::vector<TextGraphemeColumn> build_text_grapheme_columns(const TextShapeRun& run) {
  auto columns = segment_text_graphemes(run.text);
  assign_text_grapheme_columns(run, columns);
  return columns;
}

void assign_text_grapheme_columns(const TextShapeRun& run, std::span<TextGraphemeColumn> columns) {
  if (columns.empty()) return;
  const float scale = normalized_scale(run.scale);
  // Ordinary labels may include multibyte characters but still have one
  // glyph per grapheme. Require identical byte ranges, not just counts:
  // a ligature and a split cluster can cancel one another out.
  if (columns.size() == run.glyphs.size() &&
      std::ranges::equal(columns, run.glyphs, [](const auto& column, const auto& glyph) {
        return column.byte_start == glyph.byte_offset &&
               column.byte_end - column.byte_start == glyph.byte_length;
      })) {
    for (std::size_t i = 0; i < columns.size(); ++i) {
      auto& column = columns[i];
      column.glyph_start = i;
      column.glyph_end = i + 1;
      column.advance = run.glyphs[i].advance;
      column.device_advance = column.advance * scale;
    }
    return;
  }
  for (std::size_t glyph = 0, cursor = 0; glyph < run.glyphs.size();) {
    const auto cluster = next_cluster(run, glyph);
    glyph = cluster.glyph_end;
    while (cursor < columns.size() &&
           columns[cursor].byte_end <= cluster.byte_start) {
      cursor += 1U;
    }
    std::size_t first = std::min(cursor, columns.size() - 1U);
    std::size_t last = first;
    while (last < columns.size() &&
           columns[last].byte_start < std::max(cluster.byte_end,
                                               cluster.byte_start + 1U)) {
      last += 1U;
    }
    if (last == first) {
      last = first + 1U;
    }
    assign_cluster(columns, first, last, cluster, scale);
  }
  std::size_t previous_end = 0;
  for (TextGraphemeColumn& column : columns) {
    if (column.glyph_start == unset_glyph) {
      column.glyph_start = previous_end;
      column.glyph_end = previous_end;
    }
    previous_end = column.glyph_end;
  }
}

} // namespace cgpui
