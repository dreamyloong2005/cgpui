#include "dx12_buffers_internal.hpp"

namespace cgpui {
namespace {
Result<Dx12Ptr<ID3D12Resource>> create_buffer(ID3D12Device& device, UINT64 size,
    D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES initial) {
  D3D12_HEAP_PROPERTIES properties{};
  properties.Type = heap;
  D3D12_RESOURCE_DESC descriptor{};
  descriptor.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  descriptor.Width = size;
  descriptor.Height = 1;
  descriptor.DepthOrArraySize = 1;
  descriptor.MipLevels = 1;
  descriptor.SampleDesc.Count = 1;
  descriptor.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  descriptor.Flags = flags;
  Dx12Ptr<ID3D12Resource> resource;
  const HRESULT result = device.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE,
      &descriptor, initial, nullptr, IID_PPV_ARGS(&resource));
  if (FAILED(result)) return std::unexpected(dx12_error(result, "buffer allocation"));
  return resource;
}
} // namespace

Result<Dx12Ptr<ID3D12Resource>> dx12_create_buffer(
    ID3D12Device& device, UINT64 size, D3D12_HEAP_TYPE heap) {
  const auto initial = heap == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST :
                                                          D3D12_RESOURCE_STATE_GENERIC_READ;
  return create_buffer(device, size, heap, D3D12_RESOURCE_FLAG_NONE, initial);
}

Result<Dx12Ptr<ID3D12Resource>> dx12_create_uav_buffer(ID3D12Device& device, UINT64 size) {
  return create_buffer(device, size, D3D12_HEAP_TYPE_DEFAULT,
                       D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
}

} // namespace cgpui
