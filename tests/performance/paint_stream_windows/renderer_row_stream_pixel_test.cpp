#include "../paint_stream/row_writer.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"
#include "../../renderer/renderer_pixel_test_support.hpp"
#include "../../renderer/renderer_text_pixel_shape_support.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/paint.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>

namespace {
using namespace cgpui;
using namespace cgpui_test;
using lab::paint_stream::RowWriter;

// The black side columns must not leak into the cropped, nearest-sampled icon.
ImageAsset icon() {
  return {.id = {971415}, .logical_size = {4, 2},
          .bitmap = {.width = 4, .height = 2, .stride = 16, .format = ImageFormat::rgba8_unorm,
              .pixels = {0, 0, 0, 255, 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 0, 255,
                         0, 0, 0, 255, 255, 0, 255, 255, 0, 255, 255, 255, 0, 0, 0, 255}}};
}

void scene(auto& list, const TextMeasurement& text, ImageAssetDescriptor asset, bool alternate) {
  constexpr Color red{1, 0, 0, 1}, green{0, 1, 0, 1}, white{1, 1, 1, 1}, yellow{1, 1, 0, 1};
  list.fill_rect({{28, 4}, {32, 32}}, {0, 0, 1, 1});
  list.push_metadata({.transform = AffineTransform::translation(alternate ? 4.F : 0.F, 0)});
  list.push_clip({{2, 2}, {50, 32}});
  list.fill_measured_text({{4, 4}, {24, 28}}, white, text);
  list.draw_image({{28, 8}, {28, 24}}, asset, Rect{{1, 0}, {2, 2}},
                  alternate ? yellow : white, ImageSamplingMode::nearest);
  list.pop_clip();
  list.pop_metadata();
  // Cover the bottom of the icon and extend beyond the old clip.
  list.fill_rect({{42, 28}, {16, 20}}, alternate ? red : green);
}

bool visible(const RendererFramePixels& pixels, bool alternate) {
  // Only the glyph has ink in all three channels. Reject a blank/solid proxy.
  const auto ink = text_ink_shape(pixels);
  const unsigned dx = alternate ? 4 : 0;
  const std::uint8_t blue = alternate ? 0 : 255;
  constexpr std::array<std::uint8_t, 4> red{255, 0, 0, 255}, green{0, 255, 0, 255};
  const auto marker = alternate ? red : green;
  return ink.shaped() && ink.right <= 28 && ink.bottom <= 34 &&
         pixel_near(pixels, 1, 1, {0, 0, 0, 255}) &&
         pixel_near(pixels, 33 + dx, 12, {255, 0, 0, 255}) &&
         pixel_near(pixels, 48 + dx, 12, {0, 255, 0, 255}) &&
         pixel_near(pixels, 33 + dx, 24, {255, 0, blue, 255}) &&
         pixel_near(pixels, 48 + dx, 24, {0, 255, blue, 255}) &&
         pixel_near(pixels, 54 + dx, 12, {0, 0, 255, 255}) &&
         pixel_near(pixels, 50, 30, marker) && pixel_near(pixels, 57, 46, marker);
}

bool counts(const RendererDrawCounts& draws) {
  return !draws.saturated && draws.total_count == 4 && draws.solid_rect_count == 2 &&
         draws.text_count == 1 && draws.image_count == 1;
}

struct Sample {
  RendererFramePixels pixels;
  RendererFrameWork work;
};

std::optional<Sample> capture(Renderer& renderer, const char* path, bool alternate,
                              const ImageAsset* seed, auto paint) {
  auto frame = begin_pixel_capture(renderer);
  if (!frame) return std::nullopt;
  (*frame)->clear({0, 0, 0, 1});
  if (seed) (*frame)->upload_image(*seed);
  paint(**frame);
  if (!pixel_test_ok((*frame)->present(), "row stream present")) return std::nullopt;
  auto pixels = completed_pixel_capture(renderer);
  const auto* report = renderer.last_frame_diagnostic_snapshot();
  if (!pixels || !visible(*pixels, alternate) || !report || !report->work.exact_match() ||
      !counts(report->planned_draws) || !counts(report->submitted_draws) ||
      !report->dropped_resources.empty()) return std::nullopt;
  const auto work = report->work.submitted_work;
  const auto uploads = report->upload_bytes;
  if (!work.batch_count || work.command_count != 4 || work.draw_count != 4 ||
      uploads.saturated || uploads.total_byte_count != work.upload_byte_count ||
      uploads.total_byte_count != uploads.image_byte_count + uploads.glyph_atlas_byte_count ||
      uploads.image_byte_count != (seed ? seed->bitmap.pixels.size() : 0) ||
      bool(uploads.glyph_atlas_byte_count) != bool(seed)) return std::nullopt;
  std::cout << "ROW_STREAM_FRAME path=" << path << " alternate=" << alternate
            << " batches=" << work.batch_count << " commands=" << work.command_count
            << " draws=" << work.draw_count << " image_bytes=" << uploads.image_byte_count
            << " glyph_bytes=" << uploads.glyph_atlas_byte_count << '\n';
  return Sample{std::move(*pixels), work};
}

bool matches(const Sample& expected, const Sample& actual) {
  return actual.work == expected.work && actual.pixels.width == expected.pixels.width &&
         actual.pixels.height == expected.pixels.height && actual.pixels.encoding == expected.pixels.encoding &&
         actual.pixels.rgba8 == expected.pixels.rgba8;
}
} // namespace

int main() {
  RendererPixelTestWindow window(L"CGPUIRowStreamPixel", L"CGPUI Row Stream Pixel Test");
  if (!window.valid()) return 1;
  const auto extent = window.framebuffer_size();
  auto renderer = create_pixel_test_renderer({.native_surface = window.surface(),
      .framebuffer_size = extent, .scale = {1}});
  if (!renderer) return 2;
  const auto device = (*renderer)->backend_info();
  const auto image = icon();
  const auto asset = describe_image_asset(image);
  const auto text = measure_text("A", {.family = "Segoe UI"}, 20);
  const auto ordinary = [&](bool alternate, const ImageAsset* seed) {
    PaintList list;
    scene(list, text, asset, alternate);
    return capture(**renderer, seed ? "warm" : "list", alternate, seed, [&](RenderFrame& frame) {
      for (const auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
    });
  };
  // Prime both caches once, then require zero uploads on both paths. Alternate
  // even at path boundaries so a repeated last-frame capture cannot pass.
  if (!ordinary(true, &image)) return 3;
  std::array<Sample, 2> reference;
  for (bool alternate : {false, true}) {
    auto sample = ordinary(alternate, nullptr);
    if (!sample || static_cast<float>(sample->pixels.width) != extent.width ||
        static_cast<float>(sample->pixels.height) != extent.height) return 4;
    reference[alternate] = std::move(*sample);
  }
  for (bool alternate : {false, true}) {
    const auto stream = RowWriter::record(4 * sizeof(PaintCommand),
        [&](auto& writer) { scene(writer, text, asset, alternate); });
    if (!stream || stream->size() != 4 || stream->inline_bytes() > 4 * sizeof(PaintCommand)) return 5;
    const auto sample = capture(**renderer, "direct", alternate, nullptr,
        [&](RenderFrame& frame) { stream->replay(frame); });
    if (!sample || !matches(reference[alternate], *sample)) return 6;
  }
  const auto after = (*renderer)->backend_info();
  if (after.backend != device.backend || after.adapter_luid != device.adapter_luid ||
      after.adapter_name != device.adapter_name || after.vendor_id != device.vendor_id ||
      after.software_adapter != device.software_adapter || !after.fallback_reason.empty() ||
      after.device_generation != device.device_generation) return 7;
  std::cout << "ROW_STREAM_MATCH backend=" << pixel_backend_name(device.backend)
            << " software=" << device.software_adapter << " frames=5 comparisons=2\n";
}
