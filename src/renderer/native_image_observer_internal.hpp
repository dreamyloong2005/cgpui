#pragma once

#include <cstdint>

namespace cgpui::detail {

// Render-thread lifetime diagnostics only. Never retain the borrowed texture.
enum class NativeImage { output };
struct NativeImageObserver {
  inline static thread_local NativeImageObserver* current = nullptr;
  virtual void native_texture(NativeImage, void* borrowed) noexcept = 0;
  virtual void vulkan_memory(NativeImage, std::uint64_t key, bool allocated) noexcept = 0;

 protected:
  ~NativeImageObserver() = default;
};

} // namespace cgpui::detail
