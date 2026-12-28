#include "vulkan_damage_pixel_test_support.hpp"

#include <cstdio>

int main() {
  using cgpui_test::changes_inside;
  constexpr unsigned width = 7, height = 5;
  const cgpui::RendererFramePixels prior{.width = width, .height = height,
      .rgba8 = std::vector<std::uint8_t>(width * height * 4)};
  constexpr VkRect2D region{{2, 1}, {3, 2}};
  auto current = prior;
  if (changes_inside(region, prior, current)) return 1;
  // Vary every byte, including alpha. Then add a second change inside;
  // a test that only checks the first different byte must not pass.
  for (unsigned i = 0; i < prior.rgba8.size(); ++i) {
    const auto x = i / 4 % width, y = i / 4 / width;
    const bool inside = x >= 2 && x < 5 && y >= 1 && y < 3;
    current = prior;
    current.rgba8[i] = 1;
    for (unsigned probe : {1u, 2u}) {
      if (changes_inside(region, prior, current) != inside) {
        std::fprintf(stderr, "invalid change witness at byte %u probe %u\n", i, probe);
        return 2;
      }
      current.rgba8[(width + 2) * 4] = 2;
    }
  }
  current = prior;
  current.rgba8[(width + 2) * 4] = 1;
  if (changes_inside({{-1, 0}, {5, 5}}, prior, current) ||
      changes_inside({{1, 0}, {UINT32_MAX, 5}}, prior, current) ||
      changes_inside({{0, 0}, {width, height + 1}}, prior, current)) return 3;
  current.encoding = cgpui::RendererFramePixelEncoding::srgb;
  if (changes_inside(region, prior, current)) return 4;
  current.encoding = prior.encoding;
  current.rgba8.pop_back();
  if (changes_inside(region, current, prior) || changes_inside(region, prior, current)) return 5;
  return 0;
}
