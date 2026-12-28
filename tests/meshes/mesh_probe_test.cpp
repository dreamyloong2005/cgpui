#include "retirement.hpp"
#include "../support/linear_pixel_check.hpp"

namespace {
bool audit(bool alias) {
  using namespace cgpui::detail;
  lab::meshes::Retirement tracked{"mesh", {"color","depth"}};
  auto* hook = MeshImageObserver::current;
  if (!hook) return false;
  hook->vulkan_memory(MeshImage::color, 1, true);
  hook->vulkan_memory(MeshImage::depth, alias ? 1 : 2, true);
  hook->vulkan_memory(MeshImage::color, 1, false);
  hook->vulkan_memory(MeshImage::depth, 2, false);
  return tracked.drained("cycle") == !alias && !tracked.drained("no-new-work");
}
} // namespace

int main() {
  // The same 50% linear tint is encoded differently by UNORM and sRGB
  // swapchains. Do not compare the raw staging byte to a linear expectation.
  cgpui::RendererFramePixels pixel{.width = 1, .height = 1, .rgba8 = {128,0,0,255}};
  cgpui_test::LinearPixelCheck check{pixel, "mesh"};
  if (!check.match(0, 0, {128,0,0,255}, 1)) return 1;
  pixel.encoding = cgpui::RendererFramePixelEncoding::srgb;
  pixel.rgba8[0] = 188;
  if (!check.match(0, 0, {128,0,0,255}, 1) || check.match(0, 0, {188,0,0,255}, 1)) return 2;
  if (check.match(0, 0, {128,0,0,254}, 1)) return 3;
  return audit(false) && audit(true) && !cgpui::detail::MeshImageObserver::current ? 0 : 4;
}
