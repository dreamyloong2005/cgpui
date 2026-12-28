#include "dx12_scene_internal.hpp"
#include "../scene_image_observer_internal.hpp"

namespace cgpui {

Result<void> dx12_allocate_scene_target(
    Dx12State& state, Dx12SceneTarget& slot, const Dx12TexturedDraw& draw) {
  auto allocated = dx12_allocate_depth_target(state, slot, draw.scene_width, draw.scene_height, draw.scene->clear);
  if (!allocated) return allocated;
  if (auto* observer = detail::SceneImageObserver::current) {
    observer->native_texture(detail::SceneImage::color, slot.color.resource.Get());
    observer->native_texture(detail::SceneImage::depth, slot.depth.Get());
  }
  slot.source = draw.scene;
  slot.published = false;
  slot.active = true;
  return {};
}

} // namespace cgpui
