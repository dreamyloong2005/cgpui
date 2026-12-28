#include "vulkan_damage_pixel_test_support.hpp"
#include "vulkan_damage_passes_test_support.hpp"

namespace cgpui_test {
namespace {
struct Observation {
  VkCommandBuffer buffer = VK_NULL_HANDLE;
  DamagePass pass;
  DamagePasses passes;
  unsigned acquired = 0, recorded = 0, submitted = 0, presented = 0;
  bool reliable = true;
};
struct Imports {
  PFN_vkCreateSwapchainKHR create = nullptr;
  PFN_vkAcquireNextImageKHR acquire = nullptr;
  PFN_vkCmdBeginRenderPass begin = nullptr;
  PFN_vkQueueSubmit submit = nullptr;
  PFN_vkQueuePresentKHR present = nullptr;
  VkSwapchainKHR chain = VK_NULL_HANDLE;
  VkExtent2D extent{};
  bool clipped = true;
  unsigned generation = 0;
  Observation frame;
} trace;

VKAPI_ATTR VkResult VKAPI_CALL create(VkDevice device, const VkSwapchainCreateInfoKHR* info,
    const VkAllocationCallbacks* allocator, VkSwapchainKHR* chain) {
  const auto result = trace.create(device, info, allocator, chain);
  if (result == VK_SUCCESS) {
    ++trace.generation; // Handles can be recycled across resize/device recovery.
    trace.chain = *chain;
    trace.extent = info->imageExtent;
    trace.clipped = info->clipped != VK_FALSE;
  }
  return result;
}
VKAPI_ATTR VkResult VKAPI_CALL acquire(VkDevice device, VkSwapchainKHR chain,
    std::uint64_t timeout, VkSemaphore semaphore, VkFence fence, std::uint32_t* index) {
  const auto result = trace.acquire(device, chain, timeout, semaphore, fence, index);
  if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
    auto& frame = trace.frame;
    ++frame.acquired;
    frame.reliable &= chain == trace.chain && frame.recorded == 0;
    frame.pass = {trace.generation, *index, trace.extent, {}, trace.clipped};
  }
  return result;
}
VKAPI_ATTR void VKAPI_CALL begin(VkCommandBuffer buffer, const VkRenderPassBeginInfo* info,
    VkSubpassContents contents) {
  trace.begin(buffer, info, contents);
  auto& frame = trace.frame;
  ++frame.recorded;
  frame.reliable &= frame.acquired == 1 && !frame.submitted &&
      (frame.recorded == 1 || frame.buffer == buffer);
  frame.passes.record(info->framebuffer, info->renderArea);
  frame.buffer = buffer;
  frame.pass.area = info->renderArea;
}
VKAPI_ATTR VkResult VKAPI_CALL submit(VkQueue queue, std::uint32_t count,
    const VkSubmitInfo* submits, VkFence fence) {
  const auto result = trace.submit(queue, count, submits, fence);
  if (result == VK_SUCCESS) {
    for (std::uint32_t i = 0; i < count; ++i)
      for (std::uint32_t j = 0; j < submits[i].commandBufferCount; ++j)
        if (submits[i].pCommandBuffers[j] == trace.frame.buffer) ++trace.frame.submitted;
  }
  return result;
}
VKAPI_ATTR VkResult VKAPI_CALL present(VkQueue queue, const VkPresentInfoKHR* info) {
  const auto result = trace.present(queue, info);
  if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
    auto& frame = trace.frame;
    ++frame.presented;
    frame.reliable &= frame.submitted == 1 && info->swapchainCount == 1 &&
        info->pSwapchains[0] == trace.chain && info->pImageIndices[0] == frame.pass.image;
  }
  return result;
}
} // namespace

DamageTrace::DamageTrace() {
  if (trace.create || !cgpui::vkCreateSwapchainKHR || !cgpui::vkAcquireNextImageKHR ||
      !cgpui::vkCmdBeginRenderPass || !cgpui::vkQueueSubmit || !cgpui::vkQueuePresentKHR) return;
  trace.create = cgpui::vkCreateSwapchainKHR;
  trace.acquire = cgpui::vkAcquireNextImageKHR;
  trace.begin = cgpui::vkCmdBeginRenderPass;
  trace.submit = cgpui::vkQueueSubmit;
  trace.present = cgpui::vkQueuePresentKHR;
  cgpui::vkCreateSwapchainKHR = create;
  cgpui::vkAcquireNextImageKHR = acquire;
  cgpui::vkCmdBeginRenderPass = begin;
  cgpui::vkQueueSubmit = submit;
  cgpui::vkQueuePresentKHR = present;
  installed_ = true;
}
DamageTrace::~DamageTrace() {
  if (!installed_) return;
  cgpui::vkCreateSwapchainKHR = trace.create;
  cgpui::vkAcquireNextImageKHR = trace.acquire;
  cgpui::vkCmdBeginRenderPass = trace.begin;
  cgpui::vkQueueSubmit = trace.submit;
  cgpui::vkQueuePresentKHR = trace.present;
  trace = {};
}
void DamageTrace::begin_frame() { trace.frame = {}; }
std::optional<DamagePass> DamageTrace::completed_pass(std::span<const VkExtent2D> blur_sizes) const {
  const auto& frame = trace.frame;
  if (!installed_ || !frame.reliable || frame.acquired != 1 || !frame.passes.matches(frame.pass.extent, blur_sizes) ||
      frame.submitted != 1 || frame.presented != 1) return std::nullopt;
  return frame.pass;
}
} // namespace cgpui_test
