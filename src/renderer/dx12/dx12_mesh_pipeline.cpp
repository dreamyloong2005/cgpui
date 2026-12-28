#include "dx12_mesh_internal.hpp"
#include "dx12_pipeline_state_internal.hpp"
#include "dx12_state_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {
bool matches(const Dx12MeshPipeline& slot, const MeshPass& mesh) {
  return slot.program.lock() == mesh.program && slot.layout == mesh.layout &&
      slot.depth == mesh.depth && slot.depth_write == mesh.depth_write && slot.blend == mesh.blend;
}

Result<void> create_root(Dx12State& state, Dx12Ptr<ID3D12RootSignature>& root, bool sampled) {
  // Both stages see b0. Only S5's pixel stage can Load t0; no sampler.
  D3D12_DESCRIPTOR_RANGE input{};
  input.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  input.NumDescriptors = 1;
  D3D12_ROOT_PARAMETER parameters[2]{};
  parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  parameters[0].Constants.Num32BitValues = 16;
  parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
  parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  parameters[1].DescriptorTable = {1, &input};
  parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_ROOT_SIGNATURE_DESC signature{};
  signature.NumParameters = sampled ? 2 : 1;
  signature.pParameters = parameters;
  signature.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
  Dx12Ptr<ID3DBlob> blob, errors;
  auto hr = D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "mesh root signature serialization"));
  hr = state.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                         IID_PPV_ARGS(&root));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "mesh root signature"));
  return {};
}
} // namespace

void dx12_reserve_mesh_pipelines(Dx12MeshFrame& frame, std::span<const MeshPass::Handle> meshes) {
  // Called after prior completion and parent list reset, before any new
  // draw. Keep keys needed later in the list even if draws were reordered.
  for (auto& slot : frame.pipelines) {
    if (slot.pipeline && std::ranges::none_of(meshes, [&](const auto& mesh) { return matches(slot, *mesh); }))
      slot = Dx12MeshPipeline{};
  }
}

Result<ID3D12PipelineState*> dx12_mesh_pipeline(Dx12State& state, Dx12MeshFrame& frame,
                                               const MeshPass& mesh) {
  Dx12MeshPipeline* vacant = nullptr;
  for (auto& slot : frame.pipelines) {
    if (!slot.pipeline) vacant = &slot;
    else if (matches(slot, mesh)) return slot.pipeline.Get();
  }
  if (!vacant) return std::unexpected(dx12_error(E_UNEXPECTED, "mesh pipeline capacity"));

  const auto vs = mesh.program->dxil_vertex();
  const auto ps = mesh.program->dxil_fragment();
  if (vs.empty() || ps.empty()) return std::unexpected(dx12_unsupported("mesh DXIL stages"));
  auto& root = mesh.sampled() ? frame.sampled_root : frame.root;
  if (!root) {
    if (auto ok = create_root(state, root, mesh.sampled()); !ok) return std::unexpected(ok.error());
  }

  const D3D12_INPUT_ELEMENT_DESC inputs[] = {
      {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, mesh.layout.position_offset},
      {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, mesh.layout.color_offset}};
  auto desc = dx12_pipeline_defaults(root.Get());
  desc.InputLayout = {inputs, 2};
  desc.VS = {vs.data(), vs.size_bytes()};
  desc.PS = {ps.data(), ps.size_bytes()};
  desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
  auto& depth = desc.DepthStencilState;
  depth.DepthEnable = TRUE;
  depth.DepthWriteMask = mesh.depth_write ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
  switch (mesh.depth) {
    case MeshDepth::less: depth.DepthFunc = D3D12_COMPARISON_FUNC_LESS; break;
    case MeshDepth::less_equal: depth.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL; break;
    case MeshDepth::always: depth.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS; break;
  }
  // The default pipeline uses straight source alpha. Keep the opaque
  // clear alpha intact so UI sampling never blends the result twice.
  auto& blend = desc.BlendState.RenderTarget[0];
  blend.BlendEnable = mesh.blend == MeshBlend::source_over;
  blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN |
                                D3D12_COLOR_WRITE_ENABLE_BLUE;
  Dx12Ptr<ID3D12PipelineState> pipeline;
  const auto hr = state.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pipeline));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "mesh depth pipeline"));
  *vacant = {mesh.program, mesh.layout, mesh.depth, mesh.depth_write, mesh.blend, std::move(pipeline)};
  return vacant->pipeline.Get();
}

} // namespace cgpui
