#include "rect_writer.hpp"

namespace lab::paint_stream {
using namespace cgpui;
namespace {
constexpr auto solid_bytes = sizeof(std::uint32_t) + sizeof(SolidRect);
constexpr auto rounded_bytes = sizeof(std::uint32_t) + sizeof(RoundedRectDraw);
}

bool RectWriter::prepare(std::size_t bytes, RectCounts hint) {
  // Hints allocate capacity, not commands. Validate before adding counts
  // or multiplying sizes, including on 32-bit targets.
  if (hint.solids > RectStream::rounded_tag || hint.rounded > RectStream::rounded_tag - hint.solids ||
      hint.solids > bytes / solid_bytes ||
      hint.rounded > (bytes - hint.solids * solid_bytes) / rounded_bytes) return false;
  stream_.order_.reserve(hint.solids + hint.rounded);
  stream_.solids_.reserve(hint.solids);
  stream_.rounded_.reserve(hint.rounded);
  return true;
}

void RectWriter::fill_rect(Rect rect, Color color) {
  if (!begin(solid_bytes) || stream_.size() >= RectStream::rounded_tag) return;
  SolidRect draw{.rect = rect, .color = color};
  attach(draw);
  stream_.append(std::move(draw));
  valid_ = true;
}

void RectWriter::rounded(Rect rect, Color color, BorderRadii radius,
                         bool fill, std::optional<Color> border, float width) {
  if (!begin(rounded_bytes) || stream_.size() >= RectStream::rounded_tag) return;
  RoundedRectDraw draw{
      .rect = rect, .color = color, .radius = radius, .fill_enabled = fill,
      .border_color = border, .border_width = width};
  attach(draw);
  stream_.append(std::move(draw));
  valid_ = true;
}

void RectWriter::fill_rounded_rect(Rect rect, Color color, BorderRadii radius) {
  rounded(rect, color, radius, true, std::nullopt, 0);
}

void RectWriter::fill_stroked_rounded_rect(Rect rect, Color color, BorderRadii radius,
                                           Color border, float width) {
  if (width <= 0) fill_rounded_rect(rect, color, radius);
  else rounded(rect, color, radius, true, border, width);
}

void RectWriter::stroke_rounded_rect(Rect rect, Color border, BorderRadii radius, float width) {
  if (width <= 0) return;
  rounded(rect, Color{.a = 0}, radius, false, border, width);
}

} // namespace lab::paint_stream
