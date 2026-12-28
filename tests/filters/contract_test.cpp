#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/ui/paint.hpp"
#include "../../src/renderer/filter_submission_internal.hpp"
#include "../../src/renderer/renderer_image_validation_internal.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace cgpui;
constexpr float nan_value = std::numeric_limits<float>::quiet_NaN();
constexpr float infinity = std::numeric_limits<float>::infinity();
constexpr Rect bounds{{5, 6}, {40, 50}};
constexpr std::array<std::uint8_t, 4> pixel{220, 0, 0, 127};

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool sources() {
  for (const auto bad : {-.01F, .51F, nan_value, infinity, -infinity}) {
    CHECK(!ImageFilter::create(1, 1, pixel, bad, 0));
    CHECK(!ImageFilter::create(1, 1, pixel, 0, bad));
  }
  CHECK(!ImageFilter::create(0, 0, {}));
  CHECK(!ImageFilter::create(2, 1, pixel));
  CHECK(!ImageFilter::create(1, 1, std::span{pixel}.first(3)));
  CHECK(!ImageFilter::create(1, 1, std::array<std::uint8_t, 5>{}));
  CHECK(!ImageFilter::create(UINT32_MAX, UINT32_MAX, pixel));
  CHECK(!ImageFilter::create(4097, 1, std::vector<std::uint8_t>(4097 * 4)));
  CHECK(!ImageFilter::create(2048, 2049, std::vector<std::uint8_t>(2048 * 2049 * 4)));
  CHECK(ImageFilter::create(4096, 1, std::vector<std::uint8_t>(4096 * 4), 0, .5F));
  auto input = pixel;
  const auto snapshot = ImageFilter::create(1, 1, input);
  input[0] = 0;
  CHECK(snapshot && (*snapshot)->rgba[0] == pixel[0] && (*snapshot)->horizontal == .25F);
  return true;
}

struct Sink final : RenderFrame {
  ImageDraw image;
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  void draw_image(const ImageDraw& value) override { image = value; }
  Result<void> present() override { return {}; }
};

bool paint() {
  auto filter = ImageFilter::create(1, 1, pixel);
  CHECK(filter);
  PaintList list;
  CHECK(!list.draw_filter(bounds, {}, *filter));
  CHECK(!list.draw_filter(bounds, {7}, {}));
  CHECK(!list.draw_filter({}, {7}, *filter));
  CHECK(!list.draw_filter({{infinity, 0}, {30, 40}}, {7}, *filter));
  CHECK(!list.draw_filter(bounds, {7}, *filter, static_cast<ImageSamplingMode>(42)));
  CHECK(list.commands().empty());
  list.push_clip(bounds);
  list.push_metadata({.opacity = .7F});
  CHECK(list.draw_filter(bounds, {7}, *filter, ImageSamplingMode::nearest));
  list.pop_metadata();
  list.pop_clip();
  CHECK(list.commands().size() == 1 && list.image_uploads().empty());
  // The source reference may be an earlier command in this very list.
  for (unsigned i = 0; i < 12; ++i) {
    CHECK(list.draw_filter(bounds, {8}, list.commands().front().image.filter));
    CHECK(list.commands().back().image.filter == *filter);
  }
  Sink sink;
  FrameStatistics stats{};
  submit_paint_command_to_frame(sink, list.commands().front(), &stats);
  auto& draw = sink.image;
  CHECK(stats.image_command_count == 1 && draw.filter == *filter && !draw.scene);
  CHECK(draw.clip_rect && draw.metadata.opacity == .7F && draw.sampling == ImageSamplingMode::nearest);
  CHECK(draw.asset.id.value == 7 && draw.asset.pixel_width == 1 && draw.asset.pixel_height == 1);
  CHECK(renderer_validate_image_draw(draw));
  draw.asset.stride = 4;
  CHECK(!renderer_validate_image_draw(draw));
  draw.asset.stride = 0;
  draw.asset.byte_size = 4;
  CHECK(!renderer_validate_image_draw(draw));
  draw.asset.byte_size = 0;
  draw.asset.pixel_width = 2;
  CHECK(!renderer_validate_image_draw(draw));
  std::weak_ptr<const ImageFilter> lifetime = *filter;
  filter->reset();
  list.clear();
  CHECK(!lifetime.expired() && draw.filter->renders() == 0);
  draw.filter.reset();
  CHECK(lifetime.expired());
  return true;
}

bool coverage() {
  const auto filter = ImageFilter::create(1, 1, pixel, .125F, .5F);
  CHECK(filter);
  const auto& pack = detail::FilterSubmission::programs(**filter);
  const auto horizontal = detail::FilterSubmission::constants(**filter, false);
  const auto vertical = detail::FilterSubmission::constants(**filter, true);
  CHECK(horizontal.vertical == 0 && horizontal.side == .125F);
  CHECK(vertical.vertical == 1 && vertical.side == .5F);
#if defined(_WIN32)
  constexpr bool dx = true, vk = true, metal = false;
#elif defined(__linux__)
  constexpr bool dx = false, vk = true, metal = false;
#elif defined(__APPLE__)
  constexpr bool dx = false, vk = false, metal = true;
#else
  constexpr bool dx = false, vk = false, metal = false;
#endif
  CHECK(pack.dx_vertex.empty() == !dx && pack.dx_fragment.empty() == !dx);
  CHECK(pack.vk_vertex.empty() == !vk && pack.vk_fragment.empty() == !vk);
  CHECK(pack.metal_vertex.empty() == !metal && pack.metal_fragment.empty() == !metal);
  for (auto backend : {RendererBackend::unknown, RendererBackend::dx12,
                       RendererBackend::vulkan, RendererBackend::metal}) {
    const auto available = ImageFilter::support(backend);
    const bool expected = (backend == RendererBackend::dx12 && dx) ||
                          (backend == RendererBackend::vulkan && vk) ||
                          (backend == RendererBackend::metal && metal);
    CHECK(bool(available) == expected);
    if (available) continue;
    CHECK(available.error().code == ErrorCode::unsupported_platform && !available.error().message.empty());
    PaintList list;
    list.fill_rect(bounds, {1, 0, 0, 1});
    CHECK(list.commands().size() == 1 && list.commands().front().kind == PaintCommandKind::solid_rect);
  }
  return true;
}
} // namespace

int main() {
  return sources() && paint() && coverage() ? 0 : 1;
}
