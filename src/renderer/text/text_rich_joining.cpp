#include "text_rich_joining_internal.hpp"
#include "text_cursive_internal.hpp"
#include "text_shape_cache_internal.hpp"
#include "../../core/text_prepend_internal.hpp"

#include <algorithm>

namespace cgpui::detail {
namespace {

TextShapingScript base_script(std::string_view column) {
  for (std::size_t at = 0, length; at < column.size(); at += length) {
    const auto cp = text_shaping_decode_utf8(column, at, &length);
    if (!text_prepend(cp)) return cursive_script(cp);
  }
  return TextShapingScript::common;
}

struct Window {
  std::string_view text;
  std::span<const TextGraphemeColumn> columns;

  std::size_t byte(std::size_t index) const {
    return index == columns.size() ? text.size() : columns[index].byte_start;
  }

  bool contextual(std::size_t seam) const {
    if (!seam || seam == columns.size()) return false;
    const auto right = base_script(text.substr(byte(seam), byte(seam + 1) - byte(seam)));
    if (right == TextShapingScript::common) return false;
    // A joiner groups the following letter (and its vowels) into the
    // preceding column. At its right edge the last joined base matters,
    // not the first scalar, which may itself be a leading ZWJ.
    auto left = text.substr(byte(seam - 1), byte(seam) - byte(seam - 1));
    constexpr std::string_view zwj = "\u200d";
    if (left.size() > zwj.size()) {
      const auto at = left.rfind(zwj);
      if (at != left.npos) left.remove_prefix(at + zwj.size());
    }
    return base_script(left) == right;
  }
};

bool straddles(const TextShapeRun& run, std::size_t seam) {
  return std::ranges::any_of(run.glyphs, [seam](const TextGlyphRun& glyph) {
    return glyph.byte_offset < seam && glyph.byte_offset + glyph.byte_length > seam;
  });
}
} // namespace

std::optional<std::size_t> append_rich_piece(
    NativeShapeBuilder& builder, const TextShapingRequest& request, const FontDescriptor& face,
    std::span<const TextGraphemeColumn> columns, std::size_t first, std::size_t last,
    std::optional<TextShapingDirection> direction) {
  const Window window{request.text, columns};
  // Bound work even when the font changes on every letter. Including
  // complete columns keeps vowel marks attached to their base letters.
  auto left = first, right = last;
  while (first - left < 4 && window.contextual(left)) --left;
  while (right - last < 4 && window.contextual(right)) ++right;
  auto base = window.byte(left);
  const auto start = window.byte(first);
  // Only native, single-descriptor requests reach this helper. Borrow a
  // cache hit just until this piece has been consumed. No references to it
  // survive the next lookup, which may evict it even in the retry below.
  std::optional<TextShapeRun> owned;
  TextShapingRequest key{.font = face, .font_size = request.font_size,
                         .scale = request.scale, .backend = request.backend,
                         .direction = direction.value_or(request.direction),
                         .fixed_direction = direction.has_value()};
  const auto shape = [&]() -> const TextShapeRun* {
    key.text = request.text.substr(base, window.byte(right) - base);
    if (const auto* hit = find_cached_text_shape(key)) return hit;
    return &owned.emplace(shape_and_cache_native_text(key));
  };
  const auto* piece = shape();
  // Different faces can disagree on a cluster boundary. If this face
  // would ligate with already emitted text, shape without that context.
  if (base < start && straddles(*piece, start - base)) {
    base = start;
    piece = shape();
  }
  if (piece->used_backend != request.backend.used || piece->font_fallback_faces.empty()) return {};
  if (!first) builder.add_resolved_face(piece->font_fallback_faces.front(), piece->font_metrics);

  // Native runs are in logical order. Rebase only owned glyphs and
  // faces. A cluster crossing the right seam (e.g. lam-alef) is emitted
  // exactly once in its leading letter's face, including all its marks.
  for (const auto& span : piece->font_runs) {
    std::optional<std::size_t> slot;
    for (auto i = span.glyph_start; i < span.glyph_end; ++i) {
      const auto& g = piece->glyphs[i];
      const auto at = base + g.byte_offset;
      if (at < start) continue;
      if (at >= window.byte(last)) return last;
      const auto end = at + g.byte_length;
      while (last < right && window.byte(last) < end) ++last;
      if (!slot) slot = builder.add_resolved_face(
          piece->font_fallback_faces[span.font_fallback_face_index], span.metrics);
      builder.add_glyph(*slot, {g.glyph_id, at, end, g.advance, g.offset});
    }
  }
  return last;
}

} // namespace cgpui::detail
