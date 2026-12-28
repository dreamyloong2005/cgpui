#include "dx12_compute_internal.hpp"
#include "dx12_pipeline_state_internal.hpp"
#include "dx12_state_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {

Result<void> create_root(ID3D12Device& device, bool dispatch, Dx12Ptr<ID3D12RootSignature>& root) {
  if (root) return {};
  // b0 + t0/u0 for compute; b0 + t1 for visualization. No descriptor
  // table or UAV is visible when the same storage is read by the pixel stage.
  D3D12_ROOT_PARAMETER parameters[3]{};
  parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  parameters[0].Constants.Num32BitValues = 8;
  parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
  parameters[1].Descriptor.ShaderRegister = dispatch ? 0 : 1;
  parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
  D3D12_ROOT_SIGNATURE_DESC signature{};
  signature.NumParameters = dispatch ? 3 : 2;
  signature.pParameters = parameters;
  for (UINT i = 0; i < signature.NumParameters; ++i)
    parameters[i].ShaderVisibility = dispatch ? D3D12_SHADER_VISIBILITY_ALL : D3D12_SHADER_VISIBILITY_PIXEL;
  Dx12Ptr<ID3DBlob> blob, errors;
  auto hr = D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute root signature serialization"));
  hr = device.CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute root signature"));
  return {};
}

} // namespace

Result<const Dx12ComputePipeline*> dx12_compute_pipeline(Dx12State& state, Dx12ComputeFrame& frame,
                                                        const ComputeProgram::Handle& program) {
  Dx12ComputePipeline* vacant = nullptr;
  for (auto& slot : frame.pipelines) {
    if (!slot.dispatch) vacant = &slot;
    else if (slot.program.lock() == program) return &slot;
  }
  if (!vacant) return std::unexpected(dx12_error(E_UNEXPECTED, "compute pipeline capacity"));

  const auto cs = program->dxil_compute();
  const auto vs = program->dxil_vertex();
  const auto ps = program->dxil_fragment();
  if (cs.empty() || vs.empty() || ps.empty()) return std::unexpected(dx12_unsupported("compute DXIL stages"));
  auto& device = *state.device.Get();
  if (auto ok = create_root(device, true, frame.dispatch_root); !ok) return std::unexpected(ok.error());
  if (auto ok = create_root(device, false, frame.display_root); !ok) return std::unexpected(ok.error());

  Dx12ComputePipeline next;
  next.program = program;
  D3D12_COMPUTE_PIPELINE_STATE_DESC kernel{};
  kernel.pRootSignature = frame.dispatch_root.Get();
  kernel.CS = {cs.data(), cs.size_bytes()};
  auto hr = device.CreateComputePipelineState(&kernel, IID_PPV_ARGS(&next.dispatch));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute dispatch pipeline"));
  auto display = dx12_pipeline_defaults(frame.display_root.Get());
  display.VS = {vs.data(), vs.size_bytes()};
  display.PS = {ps.data(), ps.size_bytes()};
  display.BlendState.RenderTarget[0].BlendEnable = FALSE;
  hr = device.CreateGraphicsPipelineState(&display, IID_PPV_ARGS(&next.display));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute visualization pipeline"));
  *vacant = std::move(next);
  return vacant;
}

void dx12_prune_compute_pipelines(Dx12ComputeFrame& frame, std::span<const ComputePass::Handle> passes) {
  for (auto& slot : frame.pipelines) {
    const auto program = slot.program.lock();
    if (slot.dispatch && std::ranges::none_of(passes, [&](const auto& pass) { return program == pass->program; }))
      slot = Dx12ComputePipeline{};
  }
}

} // namespace cgpui
