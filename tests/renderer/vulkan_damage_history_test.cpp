#include "vulkan_damage_history_internal.hpp"
#include "vulkan_frame_draw_order_internal.hpp"
#include "vulkan_solid_rect_geometry_internal.hpp"

#include <array>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Kind = RendererPrimitiveKind;
using Entry = VulkanFrameDrawOrderEntry;
constexpr VkExtent2D extent{128, 96};

bool area(VkRect2D rect, int x, int width) {
  return rect.offset.x == x && rect.offset.y == 9 && rect.extent.width == static_cast<unsigned>(width) &&
         rect.extent.height == 10;
}

void prepare(VulkanDamageHistory& history, float x, Color clear = {}) {
  const std::array<Entry, 1> order{{{Kind::solid_rect, 0}}};
  history.begin(extent, clear, order);
  if (auto* frame = history.candidate()) {
    auto solids = vulkan_build_solid_rect_geometry(std::array{SolidRect{.rect = {{x, 10}, {6, 8}}}});
    RectGeometry rounded;
    BoxShadowGeometry shadows;
    frame->capture(Kind::solid_rect, solids);
    frame->capture(Kind::rounded_rect, rounded);
    frame->capture(shadows);
  }
}
} // namespace

int main() {
  VulkanDamageHistory history;
  prepare(history, 4);
  CHECK(!history.candidate() && !history.acquire(0, false).extent.width);
  history.reset(3);
  const auto present = [&](std::size_t index, float x, Color clear = {}) {
    prepare(history, x, clear);
    const auto region = history.acquire(index, false);
    history.presented();
    return region;
  };
  // 2,0,1,2: the frame last drawn on image 2 is not the previous frame.
  CHECK(!present(2, 4).extent.width && !present(0, 20).extent.width && !present(1, 50).extent.width);
  CHECK(area(present(2, 7), 3, 11));
  CHECK(area(present(0, 22), 19, 10));
  CHECK(!present(0, 22).extent.width);
  CHECK(area(present(1, 44), 43, 14));

  // A successful full pass may seed the next frame; a failed frame cannot.
  const Color red{1, 0, 0, 1};
  CHECK(!present(2, 14, red).extent.width);
  CHECK(area(present(2, 15, red), 13, 9));
  prepare(history, 19, red);
  CHECK(area(history.acquire(2, false), 14, 12));
  CHECK(!present(2, 25, red).extent.width); // no presented() after last acquire
  CHECK(area(present(0, 24), 21, 10));
  prepare(history, 28);
  CHECK(!history.acquire(0, true).extent.width);
  history.presented();
  CHECK(!present(0, 30).extent.width);
  prepare(history, 35);
  CHECK(area(history.acquire(0, false), 29, 13));
  history.reset(3); // same extent and image count, different swapchain
  history.presented();
  CHECK(!present(0, 36).extent.width && !present(1, 42).extent.width);
  history.invalidate();
  CHECK(!present(1, 44).extent.width);
  prepare(history, 38);
  CHECK(!history.acquire(3, false).extent.width);
  CHECK(!present(1, 48).extent.width);

  for (auto kind : {Kind::effect, Kind::backdrop_blur, Kind::image, Kind::text}) {
    const std::array<Entry, 1> order{{{kind, 0}}};
    history.begin(extent, {}, order);
    RectGeometry empty;
    BoxShadowGeometry shadows;
    history.candidate()->capture(Kind::solid_rect, empty);
    history.candidate()->capture(Kind::rounded_rect, empty);
    history.candidate()->capture(shadows);
    CHECK(!history.candidate()->complete() && !history.acquire(1, false).extent.width);
    history.presented();
    CHECK(!present(1, 49).extent.width);
  }
  prepare(history, std::numeric_limits<float>::quiet_NaN());
  CHECK(!history.candidate()->complete());
  history.begin(extent, {}, {});
  CHECK(!history.candidate()->complete() && !history.acquire(1, false).extent.width);
  CHECK(!present(1, 50).extent.width);
  history.reset(0);
  prepare(history, 56);
  CHECK(!history.candidate());
  return 0;
}
