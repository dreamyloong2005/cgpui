#include "cgpui/renderer/text/text_measurement.hpp"

#include "text_measurement_internal.hpp"
#include "text_shape_cache_internal.hpp"

#include <string>
#include <utility>

namespace cgpui {

TextMeasurement measure_text(
    std::string_view text,
    FontDescriptor font,
    float font_size,
    DpiScale scale) {
  auto shape_run = shape_text(text, std::move(font), font_size, scale);
  auto columns = build_text_grapheme_columns(shape_run);
  return measure_shaped_text(std::move(shape_run), std::move(columns));
}

TextMeasurement measure_shaped_text(TextShapeRun&& shape_run, std::vector<TextGraphemeColumn>&& grapheme_columns,
                                    std::span<const std::uint8_t> resolved) {
  const TextLineMetrics line_metrics =
      text_line_metrics_for_shape_run(shape_run);
  const Size logical_size{
      .width = shape_run.total_advance,
      .height = line_metrics.line_height,
  };
  const Size device_size{
      .width = shape_run.device_total_advance,
      .height = line_metrics.device_line_height,
  };
  auto bidi_runs = resolved.empty() ? build_text_bidi_runs(shape_run, grapheme_columns)
                                    : build_text_bidi_runs(resolved, grapheme_columns);
  const TextShapingDirection base_direction = shape_run.direction;
  return TextMeasurement{
      .shape_run = std::move(shape_run),
      .logical_size = logical_size,
      .device_size = device_size,
      .grapheme_columns = std::move(grapheme_columns),
      .base_direction = base_direction,
      .bidi_runs = std::move(bidi_runs),
      .line_metrics = line_metrics,
  };
}

TextMeasurementResult TextMeasurementCache::measure(
    std::string_view text,
    FontDescriptor font,
    float font_size,
    DpiScale scale) {
  lookup_count_ += 1;
#if defined(_WIN32)
  // The instance cache can cross scope and thread boundaries. Do not
  // consume or publish an entry whose family may name a private face.
  if (dwrite_has_local_collection()) {
    miss_count_ += 1;
    return {.measurement = measure_text(text, std::move(font), font_size, scale)};
  }
#endif
  const TextMeasurementKey key{
      .text = std::string(text),
      .font = std::move(font),
      .font_size = font_size,
      .scale = normalized_scale(scale),
  };
  // Native resolves to the platform backend. A request for an unavailable
  // backend is distinct from an explicit deterministic fallback.
  const auto requested = select_text_shaping_backend().requested;
  for (const auto& entry : entries_) {
    if (entry.measurement.shape_run.requested_backend == requested &&
        entry.key == key) {
      hit_count_ += 1;
      return TextMeasurementResult{
          .measurement = entry.measurement,
          .cache_hit = true,
      };
    }
  }

  miss_count_ += 1;
  const TextMeasurement measurement = measure_text(
      key.text,
      key.font,
      key.font_size,
      DpiScale{.value = key.scale});
  entries_.push_back(Entry{.key = key, .measurement = measurement});
  return TextMeasurementResult{
      .measurement = measurement,
      .cache_hit = false,
  };
}

std::size_t TextMeasurementCache::entry_count() const {
  return entries_.size();
}

std::size_t TextMeasurementCache::lookup_count() const {
  return lookup_count_;
}

std::size_t TextMeasurementCache::hit_count() const {
  return hit_count_;
}

std::size_t TextMeasurementCache::miss_count() const {
  return miss_count_;
}

void TextMeasurementCache::clear() {
  entries_.clear();
}

} // namespace cgpui
