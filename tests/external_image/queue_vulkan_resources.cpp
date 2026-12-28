#include "queue_vulkan_internal.hpp"

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <bit>

namespace lab::external::vk {
namespace {
PFN_vkGetDeviceProcAddr loader() noexcept {
#ifdef _WIN32
  const auto module = GetModuleHandleW(L"vulkan-1.dll");
  if (!module) return nullptr;
  return std::bit_cast<PFN_vkGetDeviceProcAddr>(GetProcAddress(module, "vkGetDeviceProcAddr"));
#else
  return vkGetDeviceProcAddr;
#endif
}
} // namespace

bool Producer::prepare(const cgpui::VulkanImageRequest& request, const cgpui::VulkanExternalImage& image) noexcept {
  const auto resolve = loader();
  device = request.device;
  if (!resolve || !device || request.producer_family == UINT32_MAX ||
      image.status != cgpui::ExternalImageStatus::record || image.device != device ||
      !image.image || !image.lease || !image.produce) return false;
#define LOAD(name) std::bit_cast<PFN_##name>(resolve(device, #name))
  const auto get_queue = LOAD(vkGetDeviceQueue);
  const auto create_pool = LOAD(vkCreateCommandPool);
  const auto allocate = LOAD(vkAllocateCommandBuffers);
  const auto create_semaphore = LOAD(vkCreateSemaphore);
  const auto create_fence = LOAD(vkCreateFence);
  const auto begin = LOAD(vkBeginCommandBuffer);
  const auto end = LOAD(vkEndCommandBuffer);
  destroy_pool = LOAD(vkDestroyCommandPool);
  destroy_fence = LOAD(vkDestroyFence);
  destroy_semaphore = LOAD(vkDestroySemaphore);
  enqueue = LOAD(vkQueueSubmit);
  signal = LOAD(vkSignalSemaphoreKHR);
  counter = LOAD(vkGetSemaphoreCounterValueKHR);
  status = LOAD(vkGetFenceStatus);
  wait = LOAD(vkWaitForFences);
#undef LOAD
  if (!get_queue || !create_pool || !allocate || !create_semaphore || !create_fence || !begin || !end ||
      !destroy_pool || !destroy_fence || !destroy_semaphore || !enqueue || !signal || !counter ||
      !status || !wait) return false;

  // Index 1 is reserved by explicit producer opt-in. Same queue family
  // as the graphics reader, so no resource ownership transfer is needed.
  get_queue(device, request.producer_family, 1, &queue);
  if (!queue) return false;
  const VkCommandPoolCreateInfo pool_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
      .queueFamilyIndex = request.producer_family};
  VkCommandPool allocated{};
  if (create_pool(device, &pool_info, nullptr, &allocated) != VK_SUCCESS) return false;
  pool = allocated;
  const VkCommandBufferAllocateInfo allocation{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
  if (allocate(device, &allocation, &commands) != VK_SUCCESS) return false;

  const VkSemaphoreTypeCreateInfoKHR type{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO_KHR,
      .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE_KHR, .initialValue = 0};
  const VkSemaphoreCreateInfo semaphore_info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &type};
  for (auto* output : {&gate, &timeline}) {
    VkSemaphore created{};
    if (create_semaphore(device, &semaphore_info, nullptr, &created) != VK_SUCCESS) return false;
    *output = created;
  }
  const VkFenceCreateInfo fence_info{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  VkFence done{};
  if (create_fence(device, &fence_info, nullptr, &done) != VK_SUCCESS) return false;
  fence = done;

  resources = image.lease;
  const VkCommandBufferBeginInfo recording{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  if (begin(commands, &recording) != VK_SUCCESS) return false;
  image.produce(commands, resources.get());
  return end(commands) == VK_SUCCESS;
}

} // namespace lab::external::vk
#endif
