#include "paint_text_layout_internal.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::detail {

TextPaint layout_text_paint(
    Rect bounds, Color color, std::string_view text, FontDescriptor font,
    float font_size, DpiScale scale, TextMeasurementCache* cache, std::vector<std::size_t>* order) {
  return layout_text_paint(bounds, color, cache
      ? cache->measure(text, std::move(font), font_size, scale).measurement
      : measure_text(text, std::move(font), font_size, scale), order);
}

template<class M, class L>
static TextPaint make_paint(Rect bounds, Color color, M&& measurement, L&& layout,
                            std::vector<std::size_t>* order) {
  bounds.size.height = std::max(bounds.size.height, layout.logical_size.height);
  auto glyphs = text_glyph_paint_metadata(measurement, layout.lines, bounds.origin, order);
  auto&& run = std::forward<M>(measurement).shape_run;
  return TextPaint{
      .bounds = bounds,
      .color = color,
      .font = std::forward<decltype(run)>(run).font,
      .content = std::forward<decltype(run)>(run).text,
      .byte_length = run.byte_length,
      .font_size = run.font_size,
      .scale = run.scale,
      .device_font_size = run.device_font_size,
      .glyphs = std::move(glyphs),
      .lines = std::forward<L>(layout).lines,
  };
}

TextPaint layout_text_paint(Rect bounds, Color color, TextMeasurement measurement,
                            std::vector<std::size_t>* order) {
  auto layout = wrap_text_measurement(measurement, bounds.size.width);
  // Only directional lines still need the columns during glyph placement.
  if (measurement.bidi_runs.size() == 1 && !measurement.bidi_runs.front().embedding_level) {
    measurement.grapheme_columns = std::vector<TextGraphemeColumn>{};
    measurement.bidi_runs = std::vector<TextBidiRun>{};
  }
  return make_paint(bounds, color, std::move(measurement), std::move(layout), order);
}

TextPaint layout_text_paint(Rect bounds, Color color, const TextMeasurement& measurement,
                            const TextWrapLayout& layout) {
  return make_paint(bounds, color, measurement, layout, nullptr);
}

} // namespace cgpui::detail
