#pragma once

#include <cstddef>
#include <cstdint>

namespace cgpui::detail {

// Private, render-thread only. Neither the observer nor its completion
// counters own the buffers/texture. Excludes temporary transfer staging.
enum class ComputeResource { input, sums, output };
struct ComputeResourceObserver {
  inline static thread_local ComputeResourceObserver* current = nullptr;
  virtual void native_texture(ComputeResource, void* borrowed) noexcept = 0;
  virtual void vulkan_memory(ComputeResource, std::uint64_t key, bool allocated) noexcept = 0;
  // CPU input payload only. Not bytes transferred over the bus or a
  // successful submission: the frame may still be abandoned after unmap.
  virtual void input_uploaded(std::size_t bytes) noexcept = 0;

 protected:
  ~ComputeResourceObserver() = default;
};

} // namespace cgpui::detail
