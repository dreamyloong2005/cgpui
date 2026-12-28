#include "vulkan_damage_layers_test_support.hpp"
#include "renderer_pixel_test_probes.hpp"
#include "cgpui/renderer/effect_draw.hpp"

namespace cgpui_test {
namespace {
using namespace cgpui;
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel black{0, 0, 0, 255}, green{0, 255, 0, 255}, blue{0, 0, 255, 255};

void stripes(RenderFrame& frame, unsigned start, Color color) {
  for (unsigned x = start; x < start + 32; x += 4)
    frame.draw_rect({.rect = {{float(x), 0}, {2, 32}}, .color = color});
}

void paint(RenderFrame& frame, unsigned layer, unsigned step, const EffectHandle& program) {
  if (!layer) return;
  if (!program || layer == 2) {
    stripes(frame, 0, {1, 0, 0, 1});
    frame.draw_backdrop_blur({.rect = {{6, 6}, {20, 20}}, .blur_radius = 4});
  }
  // With two backdrops the second must see the intervening draw. Changing
  // parameters also exposes stale bindings or a reused first-frame result.
  if (program) {
    ShaderParams params;
    params.v[0][0] = .5f;
    params.v[1 + step % 2] = {0, 1, 0, 1};
    params.v[2 - step % 2] = {0, 0, 1, 1};
    frame.draw_effect({.fallback = {.rect = {{32, 0}, {32, 32}}, .color = {1, 0, 1, 1}},
                       .program = program, .params = params});
  } else if (layer == 2) {
    stripes(frame, 32, {0, 1, 0, 1});
  }
  if (layer == 2) frame.draw_backdrop_blur({.rect = {{38, 6}, {20, 20}}, .blur_radius = 4});
}

template<bool shader>
bool visible(const RendererFramePixels& pixels, const RendererFrameDiagnosticSnapshot& snapshot,
             unsigned layer, unsigned step) {
  const bool left = layer && (!shader || layer == 2);
  const auto half = encoded_channel(.5f, pixels.encoding);
  if (snapshot.submitted_draws.effect_count != unsigned(shader && layer) ||
      !pixel_near(pixels, 0, 16, left ? Pixel{255, 0, 0, 255} : black) ||
      !pixel_near(pixels, 2, 16, black) ||
      !pixel_near(pixels, 16, 16, left ? Pixel{half, 0, 0, 255} : black, 4)) return false;
  if (!layer || (!shader && layer == 1))
    return pixel_near(pixels, 36, 16, black) && pixel_near(pixels, 48, 16, black);
  if (!shader) return pixel_near(pixels, 36, 16, green) && pixel_near(pixels, 38, 2, black) &&
                      pixel_near(pixels, 48, 16, {0, half, 0, 255}, 4);
  const auto before = step % 2 ? blue : green;
  const auto after = step % 2 ? green : blue;
  if (!pixel_near(pixels, 36, 16, before) || !pixel_near(pixels, 60, 16, after)) return false;
  if (layer == 1) return pixel_near(pixels, 47, 16, before) && pixel_near(pixels, 48, 16, after);
  // The split now lies in the second blur. Both channels must contribute;
  // magenta fallback, unblurred bars and the previous scene all fail.
  // Sigma 4 gives the first pixel past the split roughly 55% of its
  // original color. Check direction as well as mixing on *both* sides.
  const auto high = encoded_channel(.55f, pixels.encoding);
  const auto low = encoded_channel(.45f, pixels.encoding);
  const Pixel more_green{0, high, low, 255}, more_blue{0, low, high, 255};
  return pixel_near(pixels, 47, 16, step % 2 ? more_blue : more_green, 4) &&
         pixel_near(pixels, 48, 16, step % 2 ? more_green : more_blue, 4);
}
} // namespace

int verify_damage_backdrops(const EffectHandle& effect) {
  constexpr DamageLayer backdrops[]{{"single", 1}, {"double", 2}};
  constexpr DamageLayer effects[]{{"shader", 0}, {"sandwich", 2}};
  if (effect) return verify_damage_layers({"VULKAN_DAMAGE_EFFECT", effects, paint, visible<true>}, effect);
  return verify_damage_layers({"VULKAN_DAMAGE_BACKDROP", backdrops, paint, visible<false>});
}
} // namespace cgpui_test
