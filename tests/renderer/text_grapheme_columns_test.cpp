#include "text/text_measurement_internal.hpp"

#include <initializer_list>
#include <iostream>
#include <string>
#include <utility>

namespace {
using namespace cgpui;

bool matches(const TextShapeRun& run, std::initializer_list<TextGraphemeColumn> expected) {
  const auto columns = build_text_grapheme_columns(run);
  if (columns.size() != expected.size()) {
    std::cerr << "expected " << expected.size() << " columns, got " << columns.size() << '\n';
    return false;
  }
  // The rich path needs the segmentation before shaping. Its populated
  // storage must survive final measurement, even for split clusters.
  auto pieces = segment_text_graphemes(run.text);
  const auto ends = text_grapheme_ends(run.text);
  if (pieces.size() != ends.size()) return false;
  for (std::size_t i = 0; i < ends.size(); ++i) if (pieces[i].byte_end != ends[i]) return false;
  const auto* storage = pieces.data();
  assign_text_grapheme_columns(run, pieces);
  const auto measured = measure_shaped_text(TextShapeRun(run), std::move(pieces));
  if (measured.grapheme_columns.size() != columns.size() ||
      (!columns.empty() && measured.grapheme_columns.data() != storage)) return false;
  std::size_t index = 0;
  for (const auto& want : expected) {
    const auto& got = columns[index];
    const auto& filled = measured.grapheme_columns[index];
    if (filled.byte_start != got.byte_start || filled.byte_end != got.byte_end ||
        filled.glyph_start != got.glyph_start || filled.glyph_end != got.glyph_end ||
        filled.advance != got.advance || filled.device_advance != got.device_advance) return false;
    if (got.column_start != want.column_start || got.column_end != want.column_end ||
        got.byte_start != want.byte_start || got.byte_end != want.byte_end ||
        got.glyph_start != want.glyph_start || got.glyph_end != want.glyph_end ||
        got.advance != want.advance || got.device_advance != want.device_advance) {
      std::cerr << "unexpected column " << index << " in " << run.text << '\n';
      return false;
    }
    ++index;
  }
  return true;
}
} // namespace

int main() {
  using namespace cgpui;
  TextShapeRun run;
  if (!matches(run, {})) return 1;
  // A homogeneous line needs one directional span, not a second
  // column-sized buffer. Alternating direction can still grow to N spans.
  run.text = std::string(3840, 'W');
  run.byte_length = run.text.size();
  const auto columns = build_text_grapheme_columns(run);
  const auto same = build_text_bidi_runs(run, columns);
  if (same.size() != 1 || same[0].column_end != 3840 || same.capacity() > 16) return 6;
  run.text.clear();
  for (unsigned n = 0; n < 256; ++n) run.text += "Wא";
  run.byte_length = run.text.size();
  const auto mixed = build_text_bidi_runs(run, build_text_grapheme_columns(run));
  if (mixed.size() != 512) return 7;
  for (unsigned n = 0; n < mixed.size(); ++n) {
    const auto& span = mixed[n];
    if (span.column_start != n || span.column_end != n + 1 ||
        span.byte_start != n + n / 2 || span.byte_end != (n + 1) + (n + 1) / 2 ||
        span.direction != (n % 2 ? TextShapingDirection::right_to_left
                                 : TextShapingDirection::left_to_right)) return 8;
  }

  run.text = "A海";
  run.byte_length = run.text.size();
  run.scale = {1.5F};
  run.glyphs = {{.byte_length = 1, .advance = 3},
                {.byte_offset = 1, .byte_length = 3, .advance = 6}};
  if (!matches(run, {{0, 1, 0, 1, 0, 1, 3, 4.5F}, {1, 2, 1, 4, 1, 2, 6, 9}})) return 9;

  // The middle glyph reaches furthest. All three advances belong to the
  // same ligature; its first column owns the glyphs but 1/3 of the advance.
  run.text = "ffi!";
  run.byte_length = run.text.size();
  run.scale = {1.5F};
  run.glyphs = {
      {.byte_offset = 0, .byte_length = 1, .advance = 3},
      {.byte_offset = 0, .byte_length = 3, .advance = 9},
      {.byte_offset = 0, .byte_length = 2, .advance = 6},
      {.byte_offset = 3, .byte_length = 1, .advance = 1.5F},
  };
  // Half-open columns, bytes, glyphs; logical and device advances.
  if (!matches(run, {
          {0, 1, 0, 1, 0, 3, 6, 9},
          {1, 2, 1, 2, 3, 3, 6, 9},
          {2, 3, 2, 3, 3, 3, 6, 9},
          {3, 4, 3, 4, 3, 4, 1.5F, 2.25F},
      })) return 2;

  // Base and mark are distinct shaped clusters in one grapheme. A glyph
  // with no source bytes still belongs to z, unlike the three gaps.
  run.text = ".e\u0301海z!";
  run.byte_length = run.text.size();
  run.scale = {2};
  run.glyphs = {
      {.byte_offset = 1, .byte_length = 1, .advance = 3.25F},
      {.byte_offset = 2, .byte_length = 2, .advance = 1.25F},
      {.byte_offset = 7, .byte_length = 0, .advance = 2},
  };
  if (!matches(run, {
          {0, 1, 0, 1, 0, 0, 0, 0},
          {1, 2, 1, 4, 0, 2, 4.5F, 9},
          {2, 3, 4, 7, 2, 2, 0, 0},
          {3, 4, 7, 8, 2, 3, 2, 4},
          {4, 5, 8, 9, 3, 3, 0, 0},
      })) return 3;

  // Split by graphemes, not UTF-8 lengths, even at a nonpositive scale.
  run.text = "海e\u0301!";
  run.byte_length = run.text.size();
  run.scale = {0};
  run.glyphs = {{.byte_offset = 0, .byte_length = 7, .advance = 12}};
  if (!matches(run, {
          {0, 1, 0, 3, 0, 1, 4, 4},
          {1, 2, 3, 6, 1, 1, 4, 4},
          {2, 3, 6, 7, 1, 1, 4, 4},
      })) return 4;
  run.glyphs.clear();
  return matches(run, {
      {0, 1, 0, 3, 0, 0, 0, 0},
      {1, 2, 3, 6, 0, 0, 0, 0},
      {2, 3, 6, 7, 0, 0, 0, 0},
  }) ? 0 : 5;
}
