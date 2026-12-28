#include "vulkan_damage_queries_test_support.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <new>

namespace cgpui_test {

bool DamageQueries::initialize(VkPhysicalDevice physical, VkDevice device, std::uint32_t family) noexcept {
  if (pool_ || !physical || !device || !cgpui::vkGetDeviceProcAddr ||
      !cgpui::vkGetPhysicalDeviceProperties || !cgpui::vkGetPhysicalDeviceQueueFamilyProperties) return false;
  std::uint32_t count = 0;
  cgpui::vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
  if (family >= count) return false;
  std::unique_ptr<VkQueueFamilyProperties[]> queues(new (std::nothrow) VkQueueFamilyProperties[count]{});
  if (!queues) return false;
  cgpui::vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, queues.get());
  if (family >= count || !(queues[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) return false;
  const auto bits = queues[family].timestampValidBits;
  VkPhysicalDeviceProperties properties{};
  cgpui::vkGetPhysicalDeviceProperties(physical, &properties);
  const auto period = properties.limits.timestampPeriod;
  if (!bits || bits > 64 || !(period > 0) || !std::isfinite(period)) return false;

  const auto create = reinterpret_cast<PFN_vkCreateQueryPool>(
      cgpui::vkGetDeviceProcAddr(device, "vkCreateQueryPool"));
  const auto destroy_pool = reinterpret_cast<PFN_vkDestroyQueryPool>(
      cgpui::vkGetDeviceProcAddr(device, "vkDestroyQueryPool"));
  const auto reset = reinterpret_cast<PFN_vkCmdResetQueryPool>(
      cgpui::vkGetDeviceProcAddr(device, "vkCmdResetQueryPool"));
  const auto write = reinterpret_cast<PFN_vkCmdWriteTimestamp>(
      cgpui::vkGetDeviceProcAddr(device, "vkCmdWriteTimestamp"));
  const auto read = reinterpret_cast<PFN_vkGetQueryPoolResults>(
      cgpui::vkGetDeviceProcAddr(device, "vkGetQueryPoolResults"));
  if (!create || !destroy_pool || !reset || !write || !read) return false;
  const VkQueryPoolCreateInfo info{.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
      .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
  VkQueryPool pool = VK_NULL_HANDLE;
  if (create(device, &info, nullptr, &pool) != VK_SUCCESS || !pool) return false;
  pool_ = pool;
  device_ = device;
  reset_ = reset;
  write_ = write;
  read_ = read;
  destroy_ = destroy_pool;
  period_ = period;
  bits_ = bits;
  return true;
}

void DamageQueries::begin(VkCommandBuffer commands) const noexcept {
  if (!pool_) return;
  reset_(commands, pool_, 0, 2);
  write_(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool_, 0);
}

void DamageQueries::end(VkCommandBuffer commands) const noexcept {
  if (pool_) write_(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool_, 1);
}

std::optional<std::uint64_t> DamageQueries::nanoseconds() const noexcept {
  if (!pool_) return std::nullopt;
  // Nonblocking result pairs: timestamp, availability. No extra GPU wait.
  std::array<std::uint64_t, 4> results{};
  const auto status = read_(device_, pool_, 0, 2, sizeof(results), results.data(),
      2 * sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
  if (status != VK_SUCCESS || !results[1] || !results[3]) return std::nullopt;
  // A frame must fit within one counter period. Unsigned subtraction also
  // handles crossing zero on a 64-bit counter without shifting by 64.
  const auto mask = std::numeric_limits<std::uint64_t>::max() >> (64 - bits_);
  const auto ticks = (results[2] - results[0]) & mask;
  const auto ns = std::round(static_cast<double>(ticks) * period_);
  if (!(ns >= 1 && ns < 0x1p64)) return std::nullopt;
  return static_cast<std::uint64_t>(ns);
}

float DamageQueries::period() const noexcept { return period_; }
std::uint32_t DamageQueries::valid_bits() const noexcept { return bits_; }

void DamageQueries::destroy() noexcept {
  if (pool_) destroy_(device_, pool_, nullptr);
  pool_ = VK_NULL_HANDLE;
  device_ = VK_NULL_HANDLE;
  reset_ = nullptr;
  write_ = nullptr;
  read_ = nullptr;
  destroy_ = nullptr;
  period_ = 0;
  bits_ = 0;
}

} // namespace cgpui_test
