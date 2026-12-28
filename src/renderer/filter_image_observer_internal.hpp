#pragma once

#include <cstddef>
#include <cstdint>

namespace cgpui::detail {

enum class FilterImage { source, scratch, output };

// Test-only on the renderer thread. A native pointer is borrowed only
// during the callback. Vulkan reports dedicated memory, not slot addresses.
struct FilterImageObserver {
  inline static thread_local FilterImageObserver* current = nullptr;
  virtual void native_texture(FilterImage, void* borrowed) noexcept = 0;
  virtual void vulkan_memory(FilterImage, std::uint64_t key, bool allocated) noexcept = 0;
  // Logical input bytes staged by the CPU. Excludes padding and does not
  // imply that a later submission succeeds or bytes cross a physical bus.
  virtual void input_staged(std::size_t) noexcept {}

 protected:
  ~FilterImageObserver() = default;
};

} // namespace cgpui::detail
