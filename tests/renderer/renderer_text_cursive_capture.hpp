#pragma once

namespace cgpui_test {
class RendererPixelTestWindow;
[[nodiscard]] bool text_cursive_capture(RendererPixelTestWindow& window);
[[nodiscard]] bool text_syriac_capture(RendererPixelTestWindow& window, const char* path);
} // namespace cgpui_test
