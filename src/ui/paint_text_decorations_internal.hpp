#pragma once

#include <cstddef>
#include <span>

namespace cgpui {
class PaintList;
struct TextPaint;

namespace detail {
// Lower an already laid out rich command to strokes behind the glyphs.
void paint_text_decorations(PaintList& list, const TextPaint& text, std::span<const std::size_t> order);
} // namespace detail
} // namespace cgpui
