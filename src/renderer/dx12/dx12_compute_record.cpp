#include "dx12_compute_internal.hpp"
#include "dx12_resource_transition_internal.hpp"

namespace cgpui {

void dx12_record_compute(ID3D12GraphicsCommandList& commands, const Dx12ComputeFrame& frame,
                         const Dx12ComputePipeline& pipeline, const Dx12ComputeTarget& target, const ComputePass& pass) {
  const auto constants = detail::ComputeSubmission::constants(pass);
  static_assert(sizeof(constants) == 8 * sizeof(UINT));
  auto& sums = *target.sums.Get();
  auto& output = *target.output.resource.Get();

  // New buffers start COMMON; buffers on the DIRECT queue decay to COMMON
  // on completion. The previous frame fence has already proved completion.
  dx12_transition(commands, sums, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
  commands.CopyBufferRegion(&sums, 0, target.input.Get(), target.input_count * sizeof(std::uint32_t),
                            target.output_count * sizeof(std::uint32_t));
  dx12_transition(commands, sums, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  commands.SetPipelineState(pipeline.dispatch.Get());
  commands.SetComputeRootSignature(frame.dispatch_root.Get());
  commands.SetComputeRoot32BitConstants(0, 8, constants.data(), 0);
  commands.SetComputeRootShaderResourceView(1, target.input->GetGPUVirtualAddress());
  commands.SetComputeRootUnorderedAccessView(2, sums.GetGPUVirtualAddress());
  commands.Dispatch(pass.groups, 1, 1);

  // The UAV -> SRV transition orders the atomics before pixel reads.
  dx12_transition(commands, sums, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                  D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  // Output starts and ends readable, including abandoned recordings.
  dx12_transition(commands, output, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                  D3D12_RESOURCE_STATE_RENDER_TARGET);
  commands.SetPipelineState(pipeline.display.Get());
  commands.SetGraphicsRootSignature(frame.display_root.Get());
  commands.SetGraphicsRoot32BitConstants(0, 8, constants.data(), 0);
  commands.SetGraphicsRootShaderResourceView(1, sums.GetGPUVirtualAddress());
  const D3D12_VIEWPORT viewport{0, 0, float(pass.width), float(pass.height), 0, 1};
  const D3D12_RECT scissor{0, 0, LONG(pass.width), LONG(pass.height)};
  commands.RSSetViewports(1, &viewport);
  commands.RSSetScissorRects(1, &scissor);
  commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  const auto rtv = target.rtv->GetCPUDescriptorHandleForHeapStart();
  commands.OMSetRenderTargets(1, &rtv, FALSE, nullptr);
  constexpr float empty[4]{};
  commands.ClearRenderTargetView(rtv, empty, 0, nullptr); // A user fragment may discard.
  commands.DrawInstanced(3, 1, 0, 0);
  commands.OMSetRenderTargets(0, nullptr, FALSE, nullptr);
  dx12_transition(commands, output, D3D12_RESOURCE_STATE_RENDER_TARGET,
                  D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

} // namespace cgpui
