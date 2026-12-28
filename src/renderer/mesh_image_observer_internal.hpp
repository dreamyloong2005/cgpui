#pragma once

#include <cstdint>

namespace cgpui::detail {

// Private S3 lifetime observation, scoped to the render thread. Borrowed
// textures are valid during the call only; Vulkan reports memory identities.
enum class MeshImage { color, depth };
struct MeshImageObserver {
  inline static thread_local MeshImageObserver* current = nullptr;
  virtual void native_texture(MeshImage, void* borrowed) noexcept = 0;
  virtual void vulkan_memory(MeshImage, std::uint64_t key, bool allocated) noexcept = 0;

 protected:
  ~MeshImageObserver() = default;
};

} // namespace cgpui::detail
