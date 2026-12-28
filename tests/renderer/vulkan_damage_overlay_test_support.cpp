#include "vulkan_damage_overlay_test_support.hpp"
#include "renderer_pixel_test_probes.hpp"
#include "renderer_text_pixel_shape_support.hpp"
#include "vulkan_damage_benchmark_test_support.hpp"
#include "cgpui/renderer/text/text_glyphs.hpp"
#include "cgpui/renderer/text/text_shape.hpp"

#include <algorithm>

namespace cgpui_test {

unsigned damage_overlay(unsigned index) {
  static_assert(damage_period == 60);
  const unsigned phase = index % damage_period / 10;
  return phase % 2 ? 1 + phase / 2 : 0;
}

void paint_damage_overlay(cgpui::RenderFrame& frame, unsigned index) {
  using namespace cgpui;
  const auto mask = damage_overlay(index);
  // Construct once during warmup. Each renderer still needs its own
  // first atlas upload and bitmap upload, including the second pixel run.
  if (mask & 1) {
    static const FontDescriptor font{.family = "Segoe UI"};
    static const TextDraw text{.bounds = {{24, 34}, {32, 32}}, .color = {1, 1, 1, 1}, .font = font,
        .content = "A", .byte_length = 1, .font_size = 24, .device_font_size = 24,
        .glyphs = text_glyph_paint_metadata(shape_text("A", font, 24), {24, 34})};
    frame.draw_text(text);
  }
  if (mask & 2) {
    static const ImageAsset image{.id = {1}, .logical_size = {1, 1},
        .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {255, 0, 0, 255}}};
    static const ImageDraw draw{.bounds = {{68, 36}, {24, 24}}, .asset = describe_image_asset(image),
                                .sampling = ImageSamplingMode::nearest};
    if (index == 30) frame.upload_image(image);
    frame.draw_image(draw);
  }
}

bool damage_overlay_ok(const cgpui::RendererFrameDiagnosticSnapshot& snapshot, unsigned index) {
  const auto mask = damage_overlay(index);
  const auto matches = [mask](const cgpui::RendererDrawCounts& draws) {
    return !draws.saturated && draws.text_count == (mask & 1) && draws.image_count == (mask >> 1);
  };
  const auto& planned = snapshot.planned_draws;
  const auto& submitted = snapshot.submitted_draws;
  const auto& dropped = snapshot.dropped_resources;
  // Damage scissoring counts skipped card geometry as missing submission
  // resources. A layer always forces a full pass and must skip nothing.
  if (!matches(planned) || !matches(submitted) || submitted.total_count > planned.total_count ||
      dropped.unsupported_primitive_count || dropped.counts.saturated || dropped.counts.text_count ||
      dropped.counts.image_count || dropped.missing_submission_resource_count != dropped.resources.size() ||
      dropped.counts.total_count != dropped.resources.size() ||
      dropped.resources.size() != planned.total_count - submitted.total_count ||
      (mask && !dropped.empty())) return false;
  const auto& bytes = snapshot.upload_bytes;
  return !bytes.saturated && (bytes.glyph_atlas_byte_count != 0) == (index == 10) &&
      bytes.image_byte_count == (index == 30 ? 4u : 0u) &&
      bytes.total_byte_count == bytes.glyph_atlas_byte_count + bytes.image_byte_count &&
      !snapshot.retained_image_byte_count_saturated &&
      snapshot.retained_image_byte_count == (index >= 30 ? 4u : 0u);
}

bool damage_overlay_visible(const cgpui::RendererFramePixels& pixels, unsigned index) {
  const auto mask = damage_overlay(index);
  // Interior of the first card below the horizontal rule, after the
  // full-window 10% tint. Neither the badge nor its shadow visits here.
  const auto channel = [&](float value) { return encoded_channel(value, pixels.encoding); };
  using Pixel = std::array<std::uint8_t, 4>;
  const Pixel card{channel(.238F), channel(.332F), channel(.415F), 255};
  const Pixel bitmap = mask & 2 ? Pixel{255, 0, 0, 255} : card;
  if (!pixel_near(pixels, 97, 48, card, 3) || !pixel_near(pixels, 80, 48, bitmap, 3) ||
      !pixel_near(pixels, 69, 37, bitmap, 3) || !pixel_near(pixels, 90, 58, bitmap, 3)) return false;
  TextInkShape ink{.left = 56, .top = 66};
  const auto threshold = channel(.55F);
  for (unsigned y = 34; y < 66; ++y) for (unsigned x = 24; x < 56; ++x) {
    if (!(mask & 1)) {
      if (!pixel_near(pixels, x, y, card, 3)) return false;
      continue;
    }
    const auto p = pixels.pixel_rgba8(x, y);
    if (!p) return false;
    if ((*p)[0] < threshold || (*p)[1] < threshold || (*p)[2] < threshold) continue;
    ++ink.pixels;
    ink.left = (std::min)(ink.left, x); ink.top = (std::min)(ink.top, y);
    ink.right = (std::max)(ink.right, x + 1); ink.bottom = (std::max)(ink.bottom, y + 1);
  }
  return !(mask & 1) || ink.shaped();
}

} // namespace cgpui_test
