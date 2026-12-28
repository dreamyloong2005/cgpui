#include "dx12_offscreen_texture_internal.hpp"
#include "dx12_command_observation_internal.hpp"
#include "dx12_state_internal.hpp"

namespace cgpui {

Result<void> dx12_allocate_offscreen_texture(Dx12State& state, UINT width, UINT height,
                                              Dx12OffscreenSource source, Dx12NativeTexture& target) {
  const bool input = source == Dx12OffscreenSource::upload;
  auto& device = *state.device.Get();
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = width;
  desc.Height = height;
  desc.DepthOrArraySize = desc.MipLevels = 1;
  desc.SampleDesc.Count = 1;
  desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  if (!input) desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  const auto initial = input ? D3D12_RESOURCE_STATE_COPY_DEST :
      source == Dx12OffscreenSource::render ? D3D12_RESOURCE_STATE_RENDER_TARGET :
                                              D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
  const auto hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
      initial, nullptr, IID_PPV_ARGS(&target.resource));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "offscreen texture allocation"));

  auto srv = state.srv_pool->allocate(device, 1);
  if (!srv) return std::unexpected(srv.error());
  D3D12_SHADER_RESOURCE_VIEW_DESC view{};
  view.Format = desc.Format;
  view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.Texture2D.MipLevels = 1;
  device.CreateShaderResourceView(target.resource.Get(), &view, srv->cpu());
  dx12_observe_command(state, {.kind = Dx12CommandEventKind::descriptor_write,
      .object = target.resource.Get(), .object2 = srv->heap(), .a = srv->cpu().ptr, .b = srv->gpu().ptr});
  target.srv = std::move(*srv);
  return {};
}

} // namespace cgpui
