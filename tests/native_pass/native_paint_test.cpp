#include "test_adapter.hpp"
#include "cgpui/ui/paint.hpp"
#include "../../src/renderer/renderer_image_validation_internal.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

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
  auto state = std::make_shared<int>(0);
  auto pass = native_test::make_pass({24,16}, state, [](const native_test::Context&, void* data) noexcept {
    ++*static_cast<int*>(data);
  }).value();
  constexpr Rect bounds{{4,7}, {48,32}};
  PaintList list;
  const NativePass::Handle borrowed{NativePass::Handle{}, pass.get()};
  if (list.draw_native(bounds, {7}, borrowed) || !list.commands().empty()) return 9;
  if (list.draw_native({}, {7}, pass) || list.draw_native(bounds, {}, pass) ||
      list.draw_native(bounds, {7}, {}) || list.draw_native(bounds, {7}, pass, static_cast<ImageSamplingMode>(99)) ||
      !list.commands().empty()) return 1;
  list.push_clip(bounds);
  list.push_metadata({.opacity = .75F});
  if (!list.draw_native(bounds, {7}, pass, ImageSamplingMode::nearest)) return 2;
  list.pop_metadata();
  list.pop_clip();
  for (int i = 0; i < 20; ++i)
    if (!list.draw_native(bounds, {8}, list.commands().front().image.native_pass) ||
        list.commands().back().image.native_pass != pass) return 3;
  Sink sink;
  FrameStatistics stats{};
  submit_paint_command_to_frame(sink, list.commands().front(), &stats);
  auto& image = sink.image;
  if (*state || stats.image_command_count != 1 || !list.image_uploads().empty() || image.native_pass != pass ||
      image.asset.pixel_width != 24 || image.asset.pixel_height != 16 || image.sampling != ImageSamplingMode::nearest ||
      !image.clip_rect || image.metadata.opacity != .75F || !renderer_validate_image_draw(image)) return 4;
  auto rejects = [&](auto change) {
    auto copy = image;
    change(copy);
    return !renderer_validate_image_draw(copy);
  };
  if (!rejects([&](auto& d) { d.native_pass = borrowed; })) return 10;
  if (!rejects([](auto& d) { ++d.asset.pixel_width; }) || !rejects([](auto& d) { ++d.asset.pixel_height; }) ||
      !rejects([](auto& d) { d.asset.stride = 4; }) || !rejects([](auto& d) { d.asset.byte_size = 1; }) ||
      !rejects([](auto& d) { d.asset.format = static_cast<ImageFormat>(2); })) return 5;
  // Marker aliases must be rejected before any other producer is inspected.
  if (!rejects([&](auto& d) { d.compute = {pass, reinterpret_cast<const ComputePass*>(pass.get())}; }) ||
      !rejects([&](auto& d) { d.filter = {pass, reinterpret_cast<const ImageFilter*>(pass.get())}; }) ||
      !rejects([&](auto& d) { d.mesh = {pass, reinterpret_cast<const MeshPass*>(pass.get())}; }) ||
      !rejects([&](auto& d) { d.scene = {pass, reinterpret_cast<const ScenePass*>(pass.get())}; })) return 6;
  std::weak_ptr<const NativePass> weak = pass;
  pass.reset();
  list.clear();
  if (weak.expired()) return 7;
  image.native_pass.reset();
  return weak.expired() && !*state ? 0 : 8;
}
