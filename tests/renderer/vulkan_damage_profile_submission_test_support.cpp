#include "vulkan_damage_profile_internal.hpp"

#include <cmath>

namespace cgpui_test::damage_profile {
using Clock = std::chrono::steady_clock;

bool retire(State& s) {
  if (!s.pending || !s.valid) return false;
  // Reject ambiguous multi-wrap intervals even when the modulo result
  // appears plausible. The enclosing CPU interval bounds the GPU interval.
  const auto elapsed = std::chrono::duration<double, std::nano>(Clock::now() - s.submitted_at);
  const auto wrap = std::ldexp(double(s.queries.period()), int(s.queries.valid_bits()));
  const auto time = s.queries.nanoseconds();
  // QPC and the hardware clock have different granularity and rates.
  // Leave a small tolerance, but reject a bogus backwards/modulo delta.
  const double upper = elapsed.count() * 1.01 + 10000.0 + s.queries.period();
  if (!time || elapsed.count() >= wrap || static_cast<double>(*time) > upper) return false;
  s.pending->gpu_ns = *time;
  s.pending = nullptr;
  s.fence = VK_NULL_HANDLE;
  return true;
}

namespace {
VKAPI_ATTR VkResult VKAPI_CALL wait(VkDevice device, std::uint32_t count, const VkFence* fences,
                                   VkBool32 all, std::uint64_t timeout) {
  auto& s = *active;
  const auto result = s.real.vkWaitForFences(device, count, fences, all, timeout);
  if (s.pending && (result != VK_SUCCESS || count != 1 || device != s.device ||
                    fences[0] != s.fence || !retire(s))) s.valid = false;
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL acquire(VkDevice device, VkSwapchainKHR chain, std::uint64_t timeout,
                                      VkSemaphore semaphore, VkFence fence, std::uint32_t* index) {
  auto& s = *active;
  const auto result = s.real.vkAcquireNextImageKHR(device, chain, timeout, semaphore, fence, index);
  if (!s.current || s.acquired || s.pending || chain != s.chain || result != VK_SUCCESS) s.valid = false;
  else {
    s.current->image = *index;
    s.acquired = true;
  }
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL submit(VkQueue queue, std::uint32_t count,
                                     const VkSubmitInfo* submissions, VkFence fence) {
  auto& s = *active;
  const auto start = Clock::now();
  const auto result = s.real.vkQueueSubmit(queue, count, submissions, fence);
  if (!s.current) return result;
  if (result != VK_SUCCESS || !s.acquired || s.pending || s.submitted || !fence ||
      count != 1 || submissions[0].commandBufferCount != 1) {
    s.valid = false;
    return result;
  }
  const auto* entry = find(submissions[0].pCommandBuffers[0]);
  if (!entry || !entry->ended || entry->image != s.current->image || entry->passes != 1) {
    s.valid = false;
    return result;
  }
  s.current->area = entry->area;
  s.current->reused = entry->epoch != s.epoch;
  s.current->draws = entry->draws;
  s.current->copies = entry->copies;
  s.submitted = true;
  s.submitted_at = start;
  s.fence = fence;
  s.pending = s.current;
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL present(VkQueue queue, const VkPresentInfoKHR* info) {
  auto& s = *active;
  const auto result = s.real.vkQueuePresentKHR(queue, info);
  if (!s.current || !s.submitted || s.presented || info->swapchainCount != 1 ||
      info->pSwapchains[0] != s.chain || info->pImageIndices[0] != s.current->image ||
      result != VK_SUCCESS) s.valid = false;
  else s.presented = true;
  return result;
}
} // namespace

void install_submission() {
  cgpui::vkWaitForFences = wait;
  cgpui::vkAcquireNextImageKHR = acquire;
  cgpui::vkQueueSubmit = submit;
  cgpui::vkQueuePresentKHR = present;
}

} // namespace cgpui_test::damage_profile
