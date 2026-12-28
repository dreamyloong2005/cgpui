#include "dx12_native_pass_internal.hpp"
#include "dx12_offscreen_texture_internal.hpp"
#include "dx12_resource_transition_internal.hpp"
#include "dx12_state_internal.hpp"
#include "../native_image_observer_internal.hpp"

#include <utility>

namespace cgpui {

Result<void> dx12_allocate_native_pass_target(Dx12State& state, Dx12NativePassTarget& slot,
                                               const NativePass::Handle& pass) {
  Dx12NativePassTarget next;
  if (auto ok = dx12_allocate_offscreen_texture(state, pass->width, pass->height,
          Dx12OffscreenSource::sampled_target, next.output); !ok) return ok;
  D3D12_DESCRIPTOR_HEAP_DESC heap{};
  heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  heap.NumDescriptors = 1;
  const auto hr = state.device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&next.rtv));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "native pass RTV"));
  state.device->CreateRenderTargetView(next.output.resource.Get(), nullptr, next.rtv->GetCPUDescriptorHandleForHeapStart());
  next.pass = pass;
  slot = std::move(next);
  if (auto* observer = detail::NativeImageObserver::current)
    observer->native_texture(detail::NativeImage::output, slot.output.resource.Get());
  return {};
}

void dx12_record_native_pass(Dx12State& state, const Dx12NativePassTarget& slot) {
  auto& commands = *state.commands.Get();
  auto& target = *slot.output.resource.Get();
  const auto& pass = *slot.pass;
  const auto rtv = slot.rtv->GetCPUDescriptorHandleForHeapStart();
  dx12_transition(commands, target, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                  D3D12_RESOURCE_STATE_RENDER_TARGET);
  commands.OMSetRenderTargets(1, &rtv, FALSE, nullptr);
  constexpr float transparent[4]{};
  commands.ClearRenderTargetView(rtv, transparent, 0, nullptr);
  const D3D12_VIEWPORT viewport{0, 0, float(pass.width), float(pass.height), 0, 1};
  const D3D12_RECT scissor{0, 0, LONG(pass.width), LONG(pass.height)};
  commands.RSSetViewports(1, &viewport);
  commands.RSSetScissorRects(1, &scissor);
  // Pending and closed providers expose only the transparent clear, never
  // the last frame's provider-owned image or an inline recorder.
  if (!detail::ExternalSubmission::external(pass))
    detail::NativeSubmission::record(pass, Dx12NativeContext{
        .device = state.device.Get(), .commands = &commands, .target = &target,
        .rtv = rtv.ptr, .width = pass.width, .height = pass.height});
  // Restore a clean DIRECT list for the next callback or UI. The parent
  // subsequently binds its own RTV, viewport, topology and draw state.
  commands.ClearState(nullptr);
  dx12_transition(commands, target, D3D12_RESOURCE_STATE_RENDER_TARGET,
                  D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

} // namespace cgpui
