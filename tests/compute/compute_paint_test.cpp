#include "fixture.hpp"
#include "cgpui/ui/paint.hpp"
#include "../../src/renderer/renderer_image_validation_internal.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <limits>

namespace {
using namespace cgpui;
struct Sink final : RenderFrame {
  ImageDraw image;
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  void draw_image(const ImageDraw& value) override { image = value; }
  Result<void> present() override { return {}; }
};
} // namespace

int main() {
  constexpr std::uint32_t input[]{1, 2, 3};
  auto compute = ComputePass::create({48,32,compute_fixture::program(),input,7}).value();
  constexpr Rect bounds{{2, 5}, {40, 30}};
  PaintList list;
  if (list.draw_compute(bounds, {}, compute) || list.draw_compute(bounds, {1}, {}) ||
      list.draw_compute({}, {1}, compute) || list.draw_compute(bounds, {1}, compute, static_cast<ImageSamplingMode>(50)) ||
      list.draw_compute({{0, std::numeric_limits<float>::infinity()}, {40, 30}}, {1}, compute) ||
      !list.commands().empty()) return 1;
  list.push_clip(bounds);
  list.push_metadata({.opacity = .7F});
  if (!list.draw_compute(bounds, {1}, compute, ImageSamplingMode::nearest)) return 2;
  list.pop_metadata();
  list.pop_clip();
  for (unsigned i = 0; i < 20; ++i) {
    if (!list.draw_compute(bounds, {2}, list.commands().front().image.compute) ||
        list.commands().back().image.compute != compute) return 3;
  }
  Sink sink;
  FrameStatistics stats{};
  submit_paint_command_to_frame(sink, list.commands().front(), &stats);
  auto& draw = sink.image;
  if (stats.image_command_count != 1 || !list.image_uploads().empty() || draw.compute != compute ||
      !draw.clip_rect || draw.metadata.opacity != .7F || draw.sampling != ImageSamplingMode::nearest ||
      draw.asset.pixel_width != 48 || draw.asset.pixel_height != 32 || !renderer_validate_image_draw(draw)) return 4;
  auto rejects = [&](auto change) {
    auto copy = draw;
    change(copy);
    return !renderer_validate_image_draw(copy);
  };
  if (!rejects([](auto& d) { ++d.asset.pixel_width; }) ||
      !rejects([](auto& d) { d.asset.stride = 4; }) ||
      !rejects([](auto& d) { d.asset.byte_size = 4; })) return 5;
  // Aliased marker pointers only test source exclusivity, never dereferenced.
  if (!rejects([](auto& d) { d.mesh = {d.compute, reinterpret_cast<const MeshPass*>(d.compute.get())}; }) ||
      !rejects([](auto& d) { d.scene = {d.compute, reinterpret_cast<const ScenePass*>(d.compute.get())}; }) ||
      !rejects([](auto& d) { d.filter = {d.compute, reinterpret_cast<const ImageFilter*>(d.compute.get())}; })) return 6;
  std::weak_ptr<const ComputePass> weak = compute;
  compute.reset();
  list.clear();
  if (weak.expired() || draw.compute->dispatches()) return 7;
  draw.compute.reset();
  return weak.expired() ? 0 : 8;
}
