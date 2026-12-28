#pragma once

#include <cstdint>

namespace cgpui::detail {

enum class SceneImage { color, depth, atlas };

// Private, opt-in observation on the thread creating and destroying the
// renderer. No resource ownership, command submission or readback here.
// DX12 and Metal expose a borrowed object only during the callback, so a
// native lifetime marker can outlive the frame. Vulkan reports the dedicated
// memory handle, not the address of a movable target slot.
struct SceneImageObserver {
  inline static thread_local SceneImageObserver* current = nullptr;
  virtual void native_texture(SceneImage, void* borrowed) noexcept = 0;
  virtual void vulkan_memory(SceneImage, std::uint64_t key, bool allocated) noexcept = 0;

 protected:
  ~SceneImageObserver() = default;
};

} // namespace cgpui::detail
