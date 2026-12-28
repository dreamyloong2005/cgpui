#include "vulkan_damage_overlay_test_support.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace {
using namespace cgpui;
using namespace cgpui_test;

struct Recorder final : RenderFrame {
  unsigned glyphs = 0, uploads = 0, images = 0;
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  void draw_text(const TextDraw& draw) override {
    if (draw.content == "A" && !draw.glyphs.empty()) ++glyphs;
  }
  void upload_image(const ImageAsset& image) override {
    if (image.bitmap.pixels.size() == 4) ++uploads;
  }
  void draw_image(const ImageDraw&) override { ++images; }
  Result<void> present() override { return {}; }
};

bool check_frame(unsigned i) {
  constexpr unsigned masks[]{0, 1, 0, 2, 0, 3};
  const auto mask = masks[(i / 10) % 6];
  Recorder frame;
  paint_damage_overlay(frame, i);
  if (damage_overlay(i) != mask || frame.glyphs != (mask & 1) || frame.images != (mask >> 1) ||
      frame.uploads != unsigned(i == 30)) return false;
  RendererFrameDiagnosticSnapshot report{};
  auto& draws = report.planned_draws;
  draws.text_count = frame.glyphs;
  draws.image_count = frame.images;
  draws.total_count = 147 + frame.glyphs + frame.images;
  report.submitted_draws = draws;
  report.retained_image_byte_count = i >= 30 ? 4 : 0;
  auto& bytes = report.upload_bytes;
  bytes.glyph_atlas_byte_count = i == 10 ? 128 : 0;
  bytes.image_byte_count = 4 * frame.uploads;
  bytes.total_byte_count = bytes.glyph_atlas_byte_count + bytes.image_byte_count;
  if (!damage_overlay_ok(report, i)) return false;
  ++bytes.image_byte_count;
  ++bytes.total_byte_count;
  if (damage_overlay_ok(report, i)) return false;
  --bytes.image_byte_count;
  --bytes.total_byte_count;
  --report.submitted_draws.total_count;
  report.dropped_resources.resources.emplace_back();
  report.dropped_resources.missing_submission_resource_count = 1;
  report.dropped_resources.counts.total_count = report.dropped_resources.counts.solid_rect_count = 1;
  if (damage_overlay_ok(report, i) != (mask == 0)) return false;
  report.dropped_resources.counts.image_count = 1;
  return !damage_overlay_ok(report, i);
}

bool pixels(RendererFramePixelEncoding encoding) {
  using Pixel = std::array<std::uint8_t, 4>;
  const Pixel card = encoding == RendererFramePixelEncoding::linear ?
      Pixel{61, 85, 106, 255} : Pixel{134, 156, 172, 255};
  RendererFramePixels p{.width = 100, .height = 70, .encoding = encoding};
  for (unsigned i = 0; i < p.width * p.height; ++i) p.rgba8.insert(p.rgba8.end(), card.begin(), card.end());
  if (!damage_overlay_visible(p, 0) || damage_overlay_visible(p, 10) || damage_overlay_visible(p, 30)) return false;
  const auto put = [&](unsigned x, unsigned y, Pixel color) {
    std::ranges::copy(color, p.rgba8.begin() + 4 * (p.width * y + x));
  };
  for (unsigned i = 0; i < 24; ++i) put(25 + i, 38 + i, {255, 255, 255, 255});
  if (damage_overlay_visible(p, 0) || !damage_overlay_visible(p, 10) || damage_overlay_visible(p, 50)) return false;
  for (unsigned y = 36; y < 60; ++y)
    for (unsigned x = 68; x < 92; ++x) put(x, y, {255, 0, 0, 255});
  if (!damage_overlay_visible(p, 50) || damage_overlay_visible(p, 30) || damage_overlay_visible(p, 10)) return false;
  put(80, 48, card);
  return !damage_overlay_visible(p, 50);
}
} // namespace

int main() {
  for (unsigned i = 0; i < 1320; ++i) {
    if (check_frame(i)) continue;
    std::fprintf(stderr, "overlay index=%u\n", i);
    return 1;
  }
  return pixels(cgpui::RendererFramePixelEncoding::linear) && pixels(cgpui::RendererFramePixelEncoding::srgb) ? 0 : 2;
}
