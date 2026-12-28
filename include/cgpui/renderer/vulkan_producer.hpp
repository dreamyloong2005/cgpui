#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

namespace cgpui {

#if defined(_WIN32) || defined(__linux__)
// Opt-in swapchain renderer for same-device external image producers.
// Requires a second graphics queue and VK_KHR_timeline_semaphore. Fails
// instead of borrowing the UI queue or overriding an explicit adapter.
// Submit between frames on the host thread. Ensure independent progress
// and drain before teardown. Recovery may retire the device during present;
// release all children with their device, not with the application.
[[nodiscard]] Result<std::unique_ptr<Renderer>> create_vulkan_renderer_with_producer(
    const RenderSurfaceDescriptor& descriptor);
#endif

} // namespace cgpui
