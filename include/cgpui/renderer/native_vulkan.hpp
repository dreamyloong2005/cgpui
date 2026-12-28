#pragma once

#include "cgpui/renderer/native_pass.hpp"

struct VkDevice_T;
struct VkCommandBuffer_T;

namespace cgpui {

// Borrowed only during recording, inside subpass 0 (one cleared RGBA8
// color attachment, no depth). Do not end the pass/buffer, submit, retain
// handles, release framework objects or re-enter CGPUI.
struct VulkanNativeContext {
  VkDevice_T* device;
  VkCommandBuffer_T* commands;
  std::uint64_t render_pass; // std::bit_cast<VkRenderPass>(render_pass)
  std::uint32_t width, height;
};

using VulkanNativeRecorder = void (*)(const VulkanNativeContext&, void*) noexcept;
[[nodiscard]] Result<NativePass::Handle> make_vulkan_native_pass(
    NativePassDescriptor desc, std::shared_ptr<void> state, VulkanNativeRecorder record);

} // namespace cgpui
