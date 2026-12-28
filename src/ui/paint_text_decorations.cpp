#include "paint_text_decorations_internal.hpp"

#include "cgpui/core/pixel_scale.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::detail {
namespace {
using enum RichTextDecoration;

// Keep the same all-or-nothing rule as the renderer's glyph foreground.
// A raw caller need not have used build_rich_text_runs.
bool decorated(const TextPaint& text) {
  const auto boundary = [&](std::size_t i) {
    return i == text.content.size() ||
           (i < text.content.size() && (text.content[i] & 0xc0) != 0x80);
  };
  bool any = false;
  std::size_t end = 0;
  for (const auto& run : text.rich_text_runs) {
    if (run.byte_start < end || run.byte_start >= run.byte_end ||
        !boundary(run.byte_start) || !boundary(run.byte_end)) return false;
    any |= run.attributes.decorations != none;
    end = run.byte_end;
  }
  return any;
}

void stroke(PaintList& list, const TextPaint& text, const TextWrapLine& line,
            const RichTextRun* run, float from, float to) {
  if (!run || from >= to || run->attributes.decorations == none) return;
  const auto color = run->attributes.foreground.value_or(text.color);
  const auto scale = normalized_scale(text.scale);
  const auto thickness = std::max(1.F, std::round(text.font_size * scale / 16)) / scale;
  const auto baseline = text.bounds.origin.y + line.origin.y + line.metrics.baseline;
  auto draw = [&](float y) {
    list.fill_rect({{from, std::round(y * scale) / scale}, {to - from, thickness}}, color);
  };
  if (rich_text_has_decoration(run->attributes.decorations, underline))
    draw(baseline + thickness);
  if (rich_text_has_decoration(run->attributes.decorations, strikethrough))
    draw(baseline - text.font_size * .32F);
}
} // namespace

void paint_text_decorations(PaintList& list, const TextPaint& text, std::span<const std::size_t> order) {
  if (!decorated(text)) return;
  const auto& runs = text.rich_text_runs;
  std::size_t index = 0;
  for (const auto& line : text.lines) {
    // The paint vector omits hard breaks. Use each line's glyph count,
    // not its original shape-run indices. Advance the pen, not the ink:
    // marks can have offsets and whitespace has no ink at all.
    float x = text.bounds.origin.x + line.origin.x, from = x;
    const RichTextRun* current = nullptr;
    for (auto i = line.glyph_start; i < line.glyph_end && index < text.glyphs.size(); ++i) {
      const auto& glyph = text.glyphs[order.empty() ? index : order[index]];
      ++index;
      const auto byte = glyph.key.byte_offset;
      if (!current || byte < current->byte_start || byte >= current->byte_end) {
        // Visual order need not follow source order. The first byte of a
        // shaped cluster owns the whole advance, just as for glyph color.
        const auto it = std::ranges::upper_bound(runs, byte, {}, &RichTextRun::byte_end);
        stroke(list, text, line, current, from, x);
        current = it == runs.end() || byte < it->byte_start ? nullptr : &*it;
        from = x;
      }
      x += glyph.advance;
    }
    stroke(list, text, line, current, from, x);
  }
}
} // namespace cgpui::detail
