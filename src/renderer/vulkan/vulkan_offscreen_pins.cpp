#include "vulkan_offscreen_pins_internal.hpp"

#include "vulkan_filter_frame_internal.hpp"
#include "vulkan_compute_frame_internal.hpp"
#include "vulkan_mesh_frame_internal.hpp"
#include "vulkan_native_frame_internal.hpp"
#include "vulkan_scene_frame_internal.hpp"

namespace cgpui {

VulkanOffscreenPins::~VulkanOffscreenPins() {
  // On success commit publishes weak identities and moves native callbacks
  // to in-flight pins. Never release in-flight references in this scope.
  for (auto& target : filters.targets) target.scheduled.reset();
  for (auto& target : scenes.targets) target.scheduled.reset();
  for (auto& target : meshes.targets) target.scheduled.reset();
  for (auto& target : computes.targets) target.scheduled.reset();
  for (auto& target : native.targets) target.discard_unsubmitted();
  native.discard_cache_update();
}

} // namespace cgpui
