#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include "../../src/renderer/vulkan/vulkan_producer_waits_internal.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace {
using namespace cgpui;

struct TimelinePoint {
  std::uint64_t timeline, value;
};

VulkanNativeTarget scheduled(TimelinePoint point) {
  VulkanNativeTarget target{};
  target.scheduled = make_vulkan_external_image({1, 1}, {},
      [](const VulkanImageRequest&, void*) noexcept { return VulkanExternalImage{}; }).value();
  target.external = {.status = ExternalImageStatus::ready, .image = 12,
                     .timeline = point.timeline, .value = point.value};
  return target;
}

// Opaque tokens only. Inspect the submission while the wait arrays are
// alive, without creating a device or submitting any work.
bool matches(std::span<const VulkanNativeTarget> targets, std::span<const TimelinePoint> expected) {
  const auto available = std::bit_cast<VkSemaphore>(std::uint64_t{1});
  const auto finished = std::bit_cast<VkSemaphore>(std::uint64_t{2});
  VkCommandBuffer commands{};
  VkSubmitInfo batch{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                     .commandBufferCount = 1, .pCommandBuffers = &commands,
                     .signalSemaphoreCount = 1, .pSignalSemaphores = &finished};
  VulkanProducerWaits waits(available, targets);
  waits.attach(batch);
  if (batch.commandBufferCount != 1 || batch.pCommandBuffers != &commands ||
      batch.signalSemaphoreCount != 1 || batch.pSignalSemaphores != &finished ||
      batch.waitSemaphoreCount != expected.size() + 1 || !batch.pWaitSemaphores ||
      batch.pWaitSemaphores[0] != available || !batch.pWaitDstStageMask ||
      batch.pWaitDstStageMask[0] != VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT) return false;
  if (expected.empty()) return batch.pNext == nullptr;

  const auto* points = static_cast<const VkTimelineSemaphoreSubmitInfoKHR*>(batch.pNext);
  if (!points || points->sType != VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO_KHR ||
      points->pNext || points->waitSemaphoreValueCount != batch.waitSemaphoreCount ||
      points->signalSemaphoreValueCount != batch.signalSemaphoreCount ||
      !points->pWaitSemaphoreValues || points->pWaitSemaphoreValues[0] != 0 ||
      !points->pSignalSemaphoreValues || points->pSignalSemaphoreValues[0] != 0) return false;
  // The producer order is immaterial, but each value and stage must use
  // the same index as its semaphore, after the binary acquisition slot.
  for (auto point : expected) {
    std::uint32_t slot = 1;
    while (slot < batch.waitSemaphoreCount &&
           batch.pWaitSemaphores[slot] != std::bit_cast<VkSemaphore>(point.timeline)) ++slot;
    if (slot == batch.waitSemaphoreCount || points->pWaitSemaphoreValues[slot] != point.value ||
        batch.pWaitDstStageMask[slot] != VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT) return false;
  }
  return true;
}
} // namespace

int main() {
  if (!matches({}, {})) return 1;
  // A previous frame's pin, an absent image and a non-timeline image
  // must all leave an ordinary binary-only submission untouched.
  std::array skipped{scheduled({10, 50}), scheduled({11, 9}), scheduled({0, 0})};
  skipped[0].in_flight = std::move(skipped[0].scheduled);
  skipped[1].external.image = 0;
  if (!matches(skipped, {})) return 2;
  skipped[1] = scheduled({10, 5});
  if (!matches(skipped, std::array{TimelinePoint{10, 5}})) return 3;

  // Neither first nor last wins. Keep all 64 bits when coalescing.
  constexpr auto high = (std::uint64_t{1} << 40) + 1;
  const std::array shared{scheduled({10, 7}), scheduled({11, 12}),
                          scheduled({10, high}), scheduled({10, 9})};
  if (!matches(shared, std::array{TimelinePoint{10, high}, TimelinePoint{11, 12}})) return 4;

  std::array<VulkanNativeTarget, detail::max_frame_native_passes> full{};
  std::array<TimelinePoint, detail::max_frame_native_passes> distinct{};
  for (std::size_t i = 0; i < full.size(); ++i) {
    distinct[i] = {20 + i, 100 + i};
    full[i] = scheduled(distinct[i]);
  }
  if (!matches(full, distinct)) return 5;
  return 0;
}
#else
int main() { return 0; }
#endif
