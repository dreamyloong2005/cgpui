#include "dx12_depth_target_internal.hpp"
#include "dx12_command_observation_internal.hpp"
#include "dx12_state_internal.hpp"

namespace cgpui {
namespace {
Result<void> attachment(ID3D12Device& device, Dx12DepthTarget& target, bool depth) {
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = target.width;
  desc.Height = target.height;
  desc.DepthOrArraySize = desc.MipLevels = 1;
  desc.SampleDesc.Count = 1;
  desc.Format = depth ? DXGI_FORMAT_D32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.Flags = depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE
                     : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  D3D12_CLEAR_VALUE clear{};
  clear.Format = desc.Format;
  if (depth) {
    clear.DepthStencil.Depth = 1;
  } else {
    clear.Color[0] = target.clear.r;
    clear.Color[1] = target.clear.g;
    clear.Color[2] = target.clear.b;
    clear.Color[3] = target.clear.a;
  }

  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  auto& resource = depth ? target.depth : target.color.resource;
  const auto initial = depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
  auto hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, initial,
      &clear, IID_PPV_ARGS(&resource));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "offscreen attachment allocation"));

  D3D12_DESCRIPTOR_HEAP_DESC views{};
  views.Type = depth ? D3D12_DESCRIPTOR_HEAP_TYPE_DSV : D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  views.NumDescriptors = 1;
  auto& handles = depth ? target.dsv : target.rtv;
  hr = device.CreateDescriptorHeap(&views, IID_PPV_ARGS(&handles));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "offscreen attachment descriptor"));
  const auto handle = handles->GetCPUDescriptorHandleForHeapStart();
  if (depth) device.CreateDepthStencilView(resource.Get(), nullptr, handle);
  else device.CreateRenderTargetView(resource.Get(), nullptr, handle);
  return {};
}
} // namespace

Result<void> dx12_allocate_depth_target(Dx12State& state, Dx12DepthTarget& slot,
                                        UINT width, UINT height, Color clear) {
  // Do not publish a partially initialized target if either attachment or
  // the UI sampling descriptor could not be allocated.
  Dx12DepthTarget next;
  next.width = width;
  next.height = height;
  next.clear = clear;
  auto& device = *state.device.Get();
  if (auto ok = attachment(device, next, false); !ok) return ok;
  if (auto ok = attachment(device, next, true); !ok) return ok;
  auto srv = state.srv_pool->allocate(device, 1);
  if (!srv) return std::unexpected(srv.error());
  D3D12_SHADER_RESOURCE_VIEW_DESC view{};
  view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.Texture2D.MipLevels = 1;
  device.CreateShaderResourceView(next.color.resource.Get(), &view, srv->cpu());
  dx12_observe_command(state, {.kind = Dx12CommandEventKind::descriptor_write,
      .object = next.color.resource.Get(), .object2 = srv->heap(), .a = srv->cpu().ptr, .b = srv->gpu().ptr});
  next.color.srv = std::move(*srv);
  slot = std::move(next);
  return {};
}

} // namespace cgpui
