#include "image_audit.hpp"

namespace {
using namespace cgpui::detail;
using namespace lab::scene3d::probe;

bool sequence() {
  ImageAudit audit;
  auto* hook = SceneImageObserver::current;
  if (!hook) return false;
  hook->vulkan_memory(SceneImage::atlas, 5, true);
  hook->vulkan_memory(SceneImage::depth, 7, true);
  hook->vulkan_memory(SceneImage::atlas, 5, false);
  hook->vulkan_memory(SceneImage::color, 5, true); // a released address may be recycled
  if (!audit.matches({1, 1, 1})) return false;
  hook->vulkan_memory(SceneImage::color, 5, false);
  hook->vulkan_memory(SceneImage::depth, 7, false);
  if (!audit.sample("balanced", 0, true)) return false;
  hook->vulkan_memory(SceneImage::atlas, 5, false);
  return !audit.matches({1, 1, 1});
}

bool mismatch(bool allocate) {
  ImageAudit audit;
  auto* hook = SceneImageObserver::current;
  hook->vulkan_memory(SceneImage::depth, 9, true);
  hook->vulkan_memory(SceneImage::color, 9, allocate);
  return !audit.matches({0, 1, 0});
}
} // namespace

int main() {
  return sequence() && mismatch(true) && mismatch(false) && !SceneImageObserver::current ? 0 : 1;
}
