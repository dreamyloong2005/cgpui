#include "dx12_depth_target_internal.hpp"
#include "dx12_resource_transition_internal.hpp"

namespace cgpui {

void dx12_begin_depth_pass(ID3D12GraphicsCommandList& commands, const Dx12DepthTarget& target) {
  // Both a newly allocated target and a completed pass start in PSR. If
  // recording is abandoned, the original GPU state therefore stays valid.
  auto& color = *target.color.resource.Get();
  dx12_transition(commands, color, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                  D3D12_RESOURCE_STATE_RENDER_TARGET);
  const auto rtv = target.rtv->GetCPUDescriptorHandleForHeapStart();
  const auto dsv = target.dsv->GetCPUDescriptorHandleForHeapStart();
  commands.OMSetRenderTargets(1, &rtv, FALSE, &dsv);
  const float clear[] = {target.clear.r, target.clear.g, target.clear.b, target.clear.a};
  commands.ClearRenderTargetView(rtv, clear, 0, nullptr);
  commands.ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
  const D3D12_VIEWPORT viewport{0, 0, float(target.width), float(target.height), 0, 1};
  const D3D12_RECT scissor{0, 0, LONG(target.width), LONG(target.height)};
  commands.RSSetViewports(1, &viewport);
  commands.RSSetScissorRects(1, &scissor);
}

void dx12_end_depth_pass(ID3D12GraphicsCommandList& commands, const Dx12DepthTarget& target) {
  commands.OMSetRenderTargets(0, nullptr, FALSE, nullptr);
  dx12_transition(commands, *target.color.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                  D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

} // namespace cgpui
