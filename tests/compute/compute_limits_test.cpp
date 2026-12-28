#include "fixture.hpp"
#include "../../src/renderer/vulkan/vulkan_compute_limits_internal.hpp"

#include <array>

int main() {
  using namespace cgpui;
  VkQueueFamilyProperties family{.queueFlags = VK_QUEUE_GRAPHICS_BIT, .queueCount = 1};
  auto families = std::span{&family, 1};
  if (vulkan_compute_queue_supported(families, 0)) return 1;
  family.queueFlags = VK_QUEUE_COMPUTE_BIT;
  if (vulkan_compute_queue_supported(families, 0)) return 2;
  family.queueFlags |= VK_QUEUE_GRAPHICS_BIT;
  if (vulkan_compute_queue_supported(families, 1) || !vulkan_compute_queue_supported(families, 0)) return 3;
  family.queueCount = 0;
  if (vulkan_compute_queue_supported(families, 0)) return 4;
  VkPhysicalDeviceLimits limits{};
  limits.maxImageDimension2D = limits.maxFramebufferWidth = limits.maxViewportDimensions[0] = 64;
  limits.maxFramebufferHeight = limits.maxViewportDimensions[1] = 32;
  limits.maxStorageBufferRange = 65 * 4;
  limits.maxPerStageDescriptorStorageBuffers = 2;
  limits.maxDescriptorSetStorageBuffers = 3;
  limits.maxPushConstantsSize = 32;
  limits.maxComputeWorkGroupCount[0] = 2;
  limits.maxComputeWorkGroupSize[0] = limits.maxComputeWorkGroupInvocations = 64;
  const auto program = compute_fixture::program();
  constexpr std::array<std::uint32_t, 65> input{};
  const auto pass = ComputePass::create({64,32,program,input,17}).value();
  if (!vulkan_compute_fits(*pass, limits)) return 5;
  for (auto field : {&limits.maxImageDimension2D, &limits.maxFramebufferWidth, &limits.maxFramebufferHeight,
       &limits.maxViewportDimensions[0], &limits.maxViewportDimensions[1], &limits.maxStorageBufferRange,
       &limits.maxPerStageDescriptorStorageBuffers, &limits.maxDescriptorSetStorageBuffers,
       &limits.maxPushConstantsSize, &limits.maxComputeWorkGroupCount[0], &limits.maxComputeWorkGroupSize[0],
       &limits.maxComputeWorkGroupInvocations}) {
    --*field;
    if (vulkan_compute_fits(*pass, limits)) return 6;
    ++*field;
  }
  const auto wide = ComputePass::create({64,32,program,std::span{input}.first(1),64}).value();
  limits.maxStorageBufferRange = 64 * 4 - 1;
  return vulkan_compute_fits(*wide, limits) ? 7 : 0;
}
