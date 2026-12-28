#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
std::string read(const char* path) {
  const auto root = CGPUI_SOURCE_ROOT;
  std::ifstream stream(std::filesystem::path(root ? root : ".") / path);
  if (!stream) throw std::runtime_error(std::string("missing focused module: ") + path);
  return {std::istreambuf_iterator<char>(stream), {}};
}
void require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}
bool has(const std::string& source, std::string_view text) {
  return source.find(text) != std::string::npos;
}
std::size_t lines(const std::string& source) {
  return std::count(source.begin(), source.end(), '\n') + 1;
}
} // namespace

int main() {
  try {
    const auto header = read("src/renderer/renderer_device_pixels_internal.hpp");
    const auto source = read("src/renderer/renderer_device_pixels.cpp");
    const auto renderer = read("src/renderer/vulkan/vulkan_renderer.cpp");
    const auto metal = read("src/renderer/metal/metal_frame.mm");
    const auto ime = read("src/platform/win32/win32_window_ime_placement.cpp");
    const auto module = read("tests/renderer/mcpp.toml") +
      read("tests/platform/mcpp.toml");
    require(lines(header) <= 30 && lines(source) <= 130 &&
            has(header, "renderer_to_device_pixels(") &&
            !has(source, "<vulkan/vulkan.h>") && !has(source, "Metal"),
            "logical-to-device conversion must stay one backend-neutral module");
    require(has(renderer, "renderer_to_device_pixels(draw, state_->scale())") &&
            has(metal, "renderer_to_device_pixels(rect, state_->scale)") &&
            has(metal, "renderer_to_device_pixels(image, state_->scale)"),
            "every recorded Vulkan and Metal draw must be converted to device pixels");
    require(has(ime, "state_.scale.value"),
            "IME placement must convert logical rects to physical pixels");
    require(has(ime, "GetFocus()") &&
            has(read("src/platform/win32/win32_window_size.cpp"), "apply_ime_text_input_placement()") &&
            has(read("src/platform/win32/win32_window_events.cpp"), "apply_ime_text_input_placement()") &&
            has(read("tests/platform/win32_ime_placement_scale_test.cpp"), "ImmGetCandidateWindow("),
            "only the focused HWND may refresh both IME forms after a scale or focus change");
    require(has(module, "\"renderer_scale_pixel_test.cpp\"") &&
            has(module, "\"vulkan_device_pixels_test.cpp\"") &&
            has(module, "\"win32_ime_placement_scale_test.cpp\"") &&
            has(module, "\"metal/metal_*.mm\""),
            "the behavior tests must be owned by the capability module");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "device pixel scale structure failed: " << error.what() << '\n';
    return 1;
  }
}
