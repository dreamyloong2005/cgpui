#include "../paint_stream/rect_snapshot.hpp"
#include "../paint_stream/rect_writer.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"
#include "../../renderer/renderer_pixel_test_support.hpp"

#include <array>
#include <iostream>
#include <optional>
#include <utility>

namespace {
using namespace cgpui;
using namespace cgpui_test;
using namespace lab::paint_stream;

// The two scenes alternate even across path boundaries. A stale readback must
// disagree at the marker and at the translated edge of the translucent layer.
void scene(auto& list, bool alternate) {
  constexpr Color red{1, 0, 0, 1}, green{0, 1, 0, 1}, blue{0, 0, 1, 1}, white{1, 1, 1, 1};
  constexpr auto radius = BorderRadii::all(4);
  list.fill_rect({{4, 4}, {24, 20}}, red);
  list.fill_rect({{32, 4}, {24, 20}}, alternate ? green : blue);
  list.fill_rounded_rect({{12, 10}, {36, 26}}, white, radius);
  list.push_metadata({.opacity = .5F, .transform = AffineTransform::translation(alternate ? 8.F : 0.F, 0)});
  list.push_clip({{20, 14}, {12, 18}});
  list.fill_rect({{12, 6}, {32, 32}}, blue);
  list.pop_clip();
  list.pop_metadata();
  list.fill_stroked_rounded_rect({{6, 40}, {24, 18}}, green, radius, red, 4);
  list.stroke_rounded_rect({{32, 40}, {24, 18}}, white, radius, 4);
}

bool probes(const RendererFramePixels& pixels, bool alternate) {
  const auto half = encoded_channel(.5F, pixels.encoding);
  return pixel_near(pixels, 1, 1, {0, 0, 0, 255}) &&
         pixel_near(pixels, 7, 7, {255, 0, 0, 255}) &&
         (alternate ? pixel_near(pixels, 52, 7, {0, 255, 0, 255})
                    : pixel_near(pixels, 52, 7, {0, 0, 255, 255})) &&
         pixel_near(pixels, alternate ? 34 : 22, 20, {half, half, 255, 255}, 3) &&
         pixel_near(pixels, alternate ? 22 : 34, 20, {255, 255, 255, 255}) &&
         pixel_near(pixels, 17, 49, {0, 255, 0, 255}) &&
         pixel_near(pixels, 34, 49, {255, 255, 255, 255}) &&
         pixel_near(pixels, 43, 49, {0, 0, 0, 255});
}

bool counts(const RendererDrawCounts& draws) {
  return !draws.saturated && draws.total_count == 6 && draws.solid_rect_count == 3 &&
         draws.rounded_rect_count == 3;
}

struct Sample {
  RendererFramePixels pixels;
  RendererFrameWork work;
};

std::optional<Sample> capture(Renderer& renderer, const char* path, bool alternate, auto paint) {
  auto frame = begin_pixel_capture(renderer);
  if (!frame) return std::nullopt;
  (*frame)->clear({0, 0, 0, 1});
  paint(**frame);
  if (!pixel_test_ok((*frame)->present(), "rect stream present")) return std::nullopt;
  auto pixels = completed_pixel_capture(renderer);
  const auto* report = renderer.last_frame_diagnostic_snapshot();
  if (!pixels || !probes(*pixels, alternate) || !report || !report->work.exact_match() ||
      !counts(report->planned_draws) || !counts(report->submitted_draws) ||
      !report->dropped_resources.empty() || report->upload_bytes.saturated ||
      report->upload_bytes.total_byte_count) return std::nullopt;
  const auto work = report->work.submitted_work;
  if (!work.batch_count || work.command_count != 6 || work.draw_count != 6 ||
      work.upload_byte_count) return std::nullopt;
  std::cout << "RECT_STREAM_FRAME path=" << path << " alternate=" << alternate
            << " batches=" << work.batch_count << " commands=" << work.command_count
            << " draws=" << work.draw_count << " uploads=" << work.upload_byte_count << '\n';
  return Sample{std::move(*pixels), work};
}

bool matches(const Sample& expected, const std::optional<Sample>& actual) {
  return actual && actual->work == expected.work && actual->pixels.width == expected.pixels.width &&
         actual->pixels.height == expected.pixels.height && actual->pixels.encoding == expected.pixels.encoding &&
         actual->pixels.rgba8 == expected.pixels.rgba8;
}
} // namespace

int main() {
  RendererPixelTestWindow window(L"CGPUIRectStreamPixel", L"CGPUI Rect Stream Pixel Test");
  if (!window.valid()) return 1;
  const auto extent = window.framebuffer_size();
  auto renderer = create_pixel_test_renderer({.native_surface = window.surface(),
      .framebuffer_size = extent, .scale = {1}});
  if (!renderer) return 2;
  const auto device = (*renderer)->backend_info();
  constexpr std::size_t budget = 6 * sizeof(PaintCommand);
  std::array<Sample, 2> reference;
  for (bool alternate : {false, true}) {
    PaintList source;
    scene(source, alternate);
    auto sample = capture(**renderer, "list", alternate, [&](RenderFrame& frame) {
      for (const auto& command : source.commands()) submit_paint_command_to_frame(frame, command, nullptr);
    });
    if (!sample || static_cast<float>(sample->pixels.width) != extent.width ||
        static_cast<float>(sample->pixels.height) != extent.height) return 3;
    reference[alternate] = std::move(*sample);
  }
  for (bool alternate : {false, true}) {
    PaintList source;
    scene(source, alternate);
    const auto packed = RectStream::pack(source, budget);
    source.clear();
    if (!packed || !matches(reference[alternate], capture(**renderer, "pack", alternate,
        [&](RenderFrame& frame) { packed->replay(frame); }))) return 4;
  }
  for (bool alternate : {false, true}) {
    const auto stream = RectWriter::record(budget, [&](auto& list) { scene(list, alternate); });
    if (!stream || !matches(reference[alternate], capture(**renderer, "direct", alternate,
        [&](RenderFrame& frame) { stream->replay(frame); }))) return 5;
  }
  for (bool alternate : {false, true}) {
    auto stream = RectWriter::record(budget, [&](auto& list) { scene(list, alternate); }, {3, 3});
    if (!stream) return 6;
    const auto commands = read_rect_commands(*stream, budget);
    stream.reset();
    if (!commands || !matches(reference[alternate], capture(**renderer, "snapshot", alternate,
        [&](RenderFrame& frame) {
          for (const auto& command : *commands) submit_paint_command_to_frame(frame, command, nullptr);
        }))) return 7;
  }
  const auto after = (*renderer)->backend_info();
  if (after.backend != device.backend || after.adapter_luid != device.adapter_luid ||
      after.software_adapter != device.software_adapter || !after.fallback_reason.empty() ||
      after.device_generation != device.device_generation) return 8;
  std::cout << "RECT_STREAM_MATCH backend=" << pixel_backend_name(device.backend)
            << " software=" << device.software_adapter << " frames=8 comparisons=6\n";
}
