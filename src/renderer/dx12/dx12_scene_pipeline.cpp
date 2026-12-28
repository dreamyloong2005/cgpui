#include "dx12_scene_internal.hpp"
#include "dx12_pipeline_state_internal.hpp"
#include "dx12_state_internal.hpp"
#include "../scene_submission_internal.hpp"

#include <cstddef>

namespace cgpui {

Result<void> dx12_create_scene_pipeline(Dx12State& state, Dx12SceneCache& cache, const ScenePass& pass) {
  if (cache.pipeline) return {};
  const auto& shaders = detail::SceneSubmission::programs(pass);
  D3D12_DESCRIPTOR_RANGE atlas{};
  atlas.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  atlas.NumDescriptors = 1;
  D3D12_ROOT_PARAMETER parameters[2]{};
  parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  parameters[0].Constants.Num32BitValues = 16;
  parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
  parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  parameters[1].DescriptorTable = {1, &atlas};
  parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_STATIC_SAMPLER_DESC sampler{};
  sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.MaxAnisotropy = 1;
  sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
  sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_ROOT_SIGNATURE_DESC signature{};
  signature.NumParameters = 2;
  signature.pParameters = parameters;
  signature.NumStaticSamplers = 1;
  signature.pStaticSamplers = &sampler;
  signature.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
  Dx12Ptr<ID3DBlob> blob, errors;
  auto hr = D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "scene root signature serialization"));
  Dx12Ptr<ID3D12RootSignature> root;
  hr = state.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "scene root signature"));

  constexpr auto xyz = DXGI_FORMAT_R32G32B32_FLOAT;
  static_assert(sizeof(SceneVertex) == 48 && offsetof(SceneVertex, uv) == 36);
  const D3D12_INPUT_ELEMENT_DESC inputs[] = {
      {"POSITION", 0, xyz, 0, offsetof(SceneVertex, position)},
      {"NORMAL", 0, xyz, 0, offsetof(SceneVertex, normal)},
      {"COLOR", 0, xyz, 0, offsetof(SceneVertex, color)},
      {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(SceneVertex, uv)}};
  auto desc = dx12_pipeline_defaults(root.Get());
  desc.InputLayout = {inputs, 4};
  desc.VS = {shaders.dx_vertex.data(), shaders.dx_vertex.size()};
  desc.PS = {shaders.dx_fragment.data(), shaders.dx_fragment.size()};
  desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
  desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
  desc.DepthStencilState.DepthEnable = TRUE;
  desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
  desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
  Dx12Ptr<ID3D12PipelineState> pipeline;
  hr = state.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pipeline));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "scene depth pipeline"));
  cache.root = std::move(root);
  cache.pipeline = std::move(pipeline);
  return {};
}

} // namespace cgpui
