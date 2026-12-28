#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

namespace cgpui_test {

// Bit 0: glyph, bit 1: bitmap. Index is absolute, including warmup.
[[nodiscard]] unsigned damage_overlay(unsigned index);
void paint_damage_overlay(cgpui::RenderFrame& frame, unsigned index);
[[nodiscard]] bool damage_overlay_ok(const cgpui::RendererFrameDiagnosticSnapshot& snapshot, unsigned index);
[[nodiscard]] bool damage_overlay_visible(const cgpui::RendererFramePixels& pixels, unsigned index);

} // namespace cgpui_test
