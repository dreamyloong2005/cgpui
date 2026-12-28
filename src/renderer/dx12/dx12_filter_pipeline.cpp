#include "dx12_filter_internal.hpp"
#include "dx12_pipeline_state_internal.hpp"
#include "dx12_state_internal.hpp"

namespace cgpui {

Result<void> dx12_create_filter_pipeline(Dx12State& state, Dx12FilterFrame& frame,
                                         const ImageFilter& filter) {
  if (frame.pipeline) return {};
  const auto& shaders = detail::FilterSubmission::programs(filter);
  if (shaders.dx_vertex.empty() || shaders.dx_fragment.empty())
    return std::unexpected(dx12_unsupported("image filter DXIL stages"));

  D3D12_DESCRIPTOR_RANGE input{};
  input.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  input.NumDescriptors = 1;
  D3D12_ROOT_PARAMETER parameters[2]{};
  parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  parameters[0].Constants.Num32BitValues = 4;
  parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  parameters[1].DescriptorTable = {1, &input};
  parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_STATIC_SAMPLER_DESC sampler{};
  sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
  sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.MaxAnisotropy = 1;
  sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
  sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_ROOT_SIGNATURE_DESC signature{};
  signature.NumParameters = 2;
  signature.pParameters = parameters;
  signature.NumStaticSamplers = 1;
  signature.pStaticSamplers = &sampler;
  Dx12Ptr<ID3DBlob> blob, errors;
  auto hr = D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "filter root signature serialization"));
  Dx12Ptr<ID3D12RootSignature> root;
  hr = state.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "filter root signature"));

  auto desc = dx12_pipeline_defaults(root.Get());
  desc.VS = {shaders.dx_vertex.data(), shaders.dx_vertex.size()};
  desc.PS = {shaders.dx_fragment.data(), shaders.dx_fragment.size()};
  desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
  Dx12Ptr<ID3D12PipelineState> pipeline;
  hr = state.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pipeline));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "filter image pipeline"));
  frame.root = std::move(root);
  frame.pipeline = std::move(pipeline);
  return {};
}

} // namespace cgpui
