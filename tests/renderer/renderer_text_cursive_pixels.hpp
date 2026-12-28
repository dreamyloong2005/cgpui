#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"

namespace cgpui_test {
inline constexpr unsigned cursive_tile_side = 96;

// Isolated, whole-word medial, rich medial; optionally ZWJ and ZWNJ.
[[nodiscard]] bool verify_cursive_pixels(const cgpui::RendererFramePixels& pixels, unsigned row,
                                         const char* name, float scale, bool joiner_controls);
} // namespace cgpui_test
