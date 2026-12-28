#pragma once

#include "cgpui/ui/paint.hpp"

namespace cgpui::detail {

// Owns the resulting command data. No references into the cache or view.
[[nodiscard]] TextPaint layout_text_paint(
    Rect bounds, Color color, std::string_view text, FontDescriptor font,
    float font_size, DpiScale scale, TextMeasurementCache* cache,
    std::vector<std::size_t>* order = nullptr);

[[nodiscard]] TextPaint layout_text_paint(Rect bounds, Color color, TextMeasurement measurement,
                                          std::vector<std::size_t>* order = nullptr);

[[nodiscard]] TextPaint layout_text_paint(Rect bounds, Color color, const TextMeasurement& measurement,
                                          const TextWrapLayout& layout);

} // namespace cgpui::detail
