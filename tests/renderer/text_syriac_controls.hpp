#pragma once

#include "cgpui/renderer/text/text_glyphs.hpp"

#include <array>
#include <optional>

namespace cgpui_test {
struct SyriacControl {
  std::string text;
  cgpui::TextGlyphPaint glyph;
};

[[nodiscard]] std::optional<std::array<SyriacControl, 2>> syriac_joiner_controls(
    const cgpui::FontDescriptor& bold, cgpui::DpiScale scale,
    const cgpui::GlyphAtlasKey& medial, const cgpui::GlyphAtlasKey& isolated);
} // namespace cgpui_test
