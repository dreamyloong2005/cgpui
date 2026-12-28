#include "row_writer.hpp"
#include "../../../src/ui/paint_text_layout_internal.hpp"

namespace lab::paint_stream {
using namespace cgpui;

bool RowWriter::prepare(std::size_t bytes, RowCounts hint) {
  const auto fits = [&](std::size_t count, std::size_t item) {
    const auto cost = sizeof(Kind) + item;
    if (count > bytes / cost) return false;
    bytes -= count * cost;
    return true;
  };
  // Validate all hints before the first reserve, including count addition.
  if (!fits(hint.solids, sizeof(SolidRect)) || !fits(hint.texts, sizeof(TextDraw)) ||
      !fits(hint.images, sizeof(ImageDraw))) return false;
  stream_.order_.reserve(hint.solids + hint.texts + hint.images);
  stream_.solids_.reserve(hint.solids);
  stream_.texts_.reserve(hint.texts);
  stream_.images_.reserve(hint.images);
  return true;
}

void RowWriter::fill_rect(Rect rect, Color color) {
  if (!begin(sizeof(Kind) + sizeof(SolidRect))) return;
  auto& draw = stream_.solids_.emplace_back();
  draw.rect = rect;
  draw.color = color;
  attach(draw);
  stream_.order_.push_back(Kind::solid);
  valid_ = true;
}

void RowWriter::fill_measured_text(Rect bounds, Color color, const TextMeasurement& measurement) {
  if (!begin(sizeof(Kind) + sizeof(TextDraw))) return;
  // Use exactly the same wrapping and directional glyph placement as the
  // normal list. Move owned layout data once; replay borrows it by const&.
  auto paint = detail::layout_text_paint(bounds, color, measurement);
  auto& draw = stream_.texts_.emplace_back();
  draw.bounds = paint.bounds;
  draw.color = paint.color;
  draw.font = std::move(paint.font);
  draw.content = std::move(paint.content);
  draw.byte_length = paint.byte_length;
  draw.font_size = paint.font_size;
  draw.scale = paint.scale;
  draw.device_font_size = paint.device_font_size;
  draw.glyphs = std::move(paint.glyphs);
  draw.lines = std::move(paint.lines);
  attach(draw);
  stream_.order_.push_back(Kind::text);
  valid_ = true;
}

void RowWriter::draw_image(Rect bounds, ImageAssetDescriptor asset, std::optional<Rect> source_rect,
                           std::optional<Color> tint, ImageSamplingMode sampling) {
  if (!begin(sizeof(Kind) + sizeof(ImageDraw))) return;
  auto& draw = stream_.images_.emplace_back();
  draw.bounds = bounds;
  draw.asset = asset;
  draw.source_rect = source_rect;
  draw.tint = tint;
  draw.sampling = sampling;
  attach(draw);
  stream_.order_.push_back(Kind::image);
  valid_ = true;
}

} // namespace lab::paint_stream
