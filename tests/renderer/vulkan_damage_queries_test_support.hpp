#pragma once

#include "vulkan_loader_windows_internal.hpp"

#include <cstdint>
#include <optional>

namespace cgpui_test {

// Single in-flight submission. Read after its normal completion fence and
// before the next submission can reset the same two timestamp slots.
class DamageQueries {
 public:
  DamageQueries() = default;
  DamageQueries(const DamageQueries&) = delete;
  DamageQueries& operator=(const DamageQueries&) = delete;

  [[nodiscard]] bool initialize(VkPhysicalDevice physical, VkDevice device, std::uint32_t family) noexcept;
  void begin(VkCommandBuffer commands) const noexcept;
  void end(VkCommandBuffer commands) const noexcept;
  [[nodiscard]] std::optional<std::uint64_t> nanoseconds() const noexcept;
  [[nodiscard]] float period() const noexcept;
  [[nodiscard]] std::uint32_t valid_bits() const noexcept;
  void destroy() noexcept; // Retire while the idle device is still alive.

 private:
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueryPool pool_ = VK_NULL_HANDLE;
  PFN_vkCmdResetQueryPool reset_ = nullptr;
  PFN_vkCmdWriteTimestamp write_ = nullptr;
  PFN_vkGetQueryPoolResults read_ = nullptr;
  PFN_vkDestroyQueryPool destroy_ = nullptr;
  float period_ = 0;
  std::uint32_t bits_ = 0;
};

} // namespace cgpui_test
