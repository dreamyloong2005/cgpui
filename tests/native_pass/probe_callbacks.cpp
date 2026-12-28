#include "probe.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include "cgpui/renderer/native_dx12.hpp"
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include <vulkan/vulkan_core.h>
#include "cgpui/renderer/native_vulkan.hpp"
#endif

#include <bit>
#include <iostream>

namespace lab::native {
namespace {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
// One moving, opaque rectangle. All other pixels must be reset to
// transparent by the framework, including on a compatible allocation hit.
constexpr float colors[][4]{{1,0,0,1}, {0,1,0,1}, {1,1,0,1}, {0,1,1,1}};

#ifdef _WIN32
void record_dx12(const cgpui::Dx12NativeContext& context, void* data) noexcept {
  auto& p = *static_cast<Pattern*>(data);
  ++p.calls;
  if (!context.device || !context.commands || !context.target || !context.rtv ||
      context.width != 32 || context.height != 32) {
    p.valid = false;
    return;
  }
  const auto desc = context.target->GetDesc();
  if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM || desc.Width != 32 || desc.Height != 32 ||
      context.commands->GetType() != D3D12_COMMAND_LIST_TYPE_DIRECT) {
    p.valid = false;
    return;
  }
  const LONG x = 2 + 5 * (p.phase % 3), y = 3 + 9 * (p.phase % 2);
  const D3D12_RECT rect{x, y, x + 18, y + 15};
  context.commands->ClearRenderTargetView({context.rtv}, colors[p.phase % 4], 1, &rect);
  // Deliberately leave the wrong state for subsequent UI.
  const D3D12_RECT tiny{0,0,1,1};
  const D3D12_VIEWPORT viewport{0,0,1,1,0,1};
  context.commands->RSSetScissorRects(1, &tiny);
  context.commands->RSSetViewports(1, &viewport);
}

PFN_vkGetDeviceProcAddr loader() noexcept {
  // Use the loader already owned by this Vulkan renderer, never establish
  // a startup dependency on vulkan-1.dll for the DX12 consumer.
  const auto module = GetModuleHandleW(L"vulkan-1.dll");
  if (!module) return nullptr;
  return std::bit_cast<PFN_vkGetDeviceProcAddr>(GetProcAddress(module, "vkGetDeviceProcAddr"));
}
#else
PFN_vkGetDeviceProcAddr loader() noexcept { return vkGetDeviceProcAddr; }
#endif

void record_vulkan(const cgpui::VulkanNativeContext& context, void* data) noexcept {
  auto& p = *static_cast<Pattern*>(data);
  ++p.calls;
  const auto resolve = loader();
  if (!resolve || !context.device || !context.commands || !context.render_pass ||
      context.width != 32 || context.height != 32) {
    p.valid = false;
    return;
  }
  const auto clear = std::bit_cast<PFN_vkCmdClearAttachments>(resolve(context.device, "vkCmdClearAttachments"));
  const auto scissor = std::bit_cast<PFN_vkCmdSetScissor>(resolve(context.device, "vkCmdSetScissor"));
  const auto viewport = std::bit_cast<PFN_vkCmdSetViewport>(resolve(context.device, "vkCmdSetViewport"));
  if (!clear || !scissor || !viewport) {
    p.valid = false;
    return;
  }
  const auto* color = colors[p.phase % 4];
  VkClearAttachment attachment{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .colorAttachment = 0};
  attachment.clearValue.color = {{color[0], color[1], color[2], color[3]}};
  const int x = 2 + 5 * (p.phase % 3), y = 3 + 9 * (p.phase % 2);
  const VkClearRect rect{.rect = {{x, y}, {18, 15}}, .baseArrayLayer = 0, .layerCount = 1};
  clear(context.commands, 1, &attachment, 1, &rect);
  const VkRect2D tiny{{0,0}, {1,1}};
  const VkViewport view{0,0,1,1,0,1};
  scissor(context.commands, 0, 1, &tiny);
  viewport(context.commands, 0, 1, &view);
}
#endif
} // namespace

Job make(cgpui::RendererBackend backend, unsigned phase, unsigned extent) {
#if defined(__APPLE__)
  if (backend == cgpui::RendererBackend::metal) return make_metal_job(phase, extent);
#else
  auto state = std::make_shared<Pattern>(Pattern{.phase = phase});
#ifdef _WIN32
  if (backend == cgpui::RendererBackend::dx12) {
    auto pass = cgpui::make_dx12_native_pass({.width = extent, .height = extent}, state, record_dx12);
    if (!pass) std::cerr << pass.error().message << '\n';
    return {pass.value_or(nullptr), state};
  }
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == cgpui::RendererBackend::vulkan) {
    auto pass = cgpui::make_vulkan_native_pass({.width = extent, .height = extent}, state, record_vulkan);
    if (!pass) std::cerr << pass.error().message << '\n';
    return {pass.value_or(nullptr), state};
  }
#endif
#endif
  return {};
}

} // namespace lab::native
