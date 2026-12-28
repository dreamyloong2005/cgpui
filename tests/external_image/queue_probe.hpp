#pragma once

#include "probe.hpp"

namespace lab::external {

bool queue_probe(cgpui::RendererBackend backend);
bool queue_cycle(Scenario& scene, cgpui::Size framebuffer, bool lose_device);

#ifdef _WIN32
bool queue_dx12_recovery(cgpui::Renderer& renderer);
// In this standalone test process only. Install before creating the device.
struct QueueVulkanHooks {
  QueueVulkanHooks();
  ~QueueVulkanHooks();
  QueueVulkanHooks(const QueueVulkanHooks&) = delete;
  QueueVulkanHooks& operator=(const QueueVulkanHooks&) = delete;
  bool installed = false;
};
bool queue_vulkan_timeout(Scenario& scene, const cgpui::NativePass::Handle& pass);
bool queue_vulkan_loss(Scenario& scene, const cgpui::NativePass::Handle& pass);
#endif

} // namespace lab::external
