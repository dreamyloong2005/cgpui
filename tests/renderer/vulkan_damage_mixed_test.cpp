#include "vulkan_damage_layers_test_support.hpp"
#include "vulkan_device_recovery_scene_test_support.hpp"
#include "renderer_text_pixel_shape_support.hpp"

namespace {
using namespace cgpui;
using namespace cgpui_test;

void paint(RenderFrame& frame, unsigned mask, unsigned i, const EffectHandle&) {
  if (mask & 1) {
    const FontDescriptor font{.family = "Segoe UI"};
    frame.draw_text({.bounds = {{4, 4}, {40, 28}}, .color = {1, 1, 1, 1}, .font = font,
        .content = "A", .byte_length = 1, .font_size = 20, .device_font_size = 20,
        .glyphs = text_glyph_paint_metadata(shape_text("A", font, 20), {4, 4})});
  }
  if (mask & 2) {
    const auto image = recovery_image();
    if (i % 10 == 0) frame.upload_image(image);
    frame.draw_image({.bounds = {{36, 36}, {16, 16}}, .asset = describe_image_asset(image),
                      .sampling = ImageSamplingMode::nearest});
  }
}

bool visible(const RendererFramePixels& pixels, const RendererFrameDiagnosticSnapshot& snapshot,
             unsigned mask, unsigned) {
  const auto& draws = snapshot.submitted_draws;
  const auto ink = text_ink_shape(pixels);
  return (draws.text_count != 0) == bool(mask & 1) && draws.image_count == bool(mask & 2) &&
         (mask & 1 ? ink.shaped() && ink.bottom < 32 : !ink.pixels) &&
         pixel_near(pixels, 42, 42, {std::uint8_t(mask & 2 ? 255 : 0), 0, 0, 255});
}
} // namespace

int main() {
  constexpr DamageLayer layers[]{{"text"}, {"image"}, {"both"}};
  return verify_damage_layers({"VULKAN_DAMAGE_MIXED", layers, paint, visible});
}
