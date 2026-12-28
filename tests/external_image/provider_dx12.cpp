#include "provider.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>

#include <cstring>
#include <memory>

namespace lab::external {
namespace {
using namespace cgpui;
using Microsoft::WRL::ComPtr;

struct Lease {
  std::shared_ptr<Counts> counts;
  ComPtr<ID3D12Resource> texture, staging;
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
  ~Lease() { if (counts) ++counts->retired; }
};

bool upload(ID3D12Device& device, const Frame& frame, Fault fault, Lease& lease) {
  const auto stride = std::size_t(frame.width) * 4;
  if (!frame.width || !frame.height || frame.pixels.size() != stride * frame.height) return false;
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = frame.width; // Including an intentional wrong extent.
  desc.Height = frame.height;
  desc.DepthOrArraySize = desc.MipLevels = 1;
  desc.Format = fault == Fault::format ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.SampleDesc.Count = 1;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  if (FAILED(device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
                                             nullptr, IID_PPV_ARGS(&lease.texture)))) return false;
  UINT64 bytes = 0;
  device.GetCopyableFootprints(&desc, 0, 1, 0, &lease.layout, nullptr, nullptr, &bytes);
  if (!bytes || bytes == UINT64_MAX || lease.layout.Footprint.RowPitch < stride) return false;
  desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width = bytes;
  desc.Height = 1;
  desc.Format = DXGI_FORMAT_UNKNOWN;
  desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  heap.Type = D3D12_HEAP_TYPE_UPLOAD;
  if (FAILED(device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ,
                                             nullptr, IID_PPV_ARGS(&lease.staging)))) return false;
  void* data = nullptr;
  constexpr D3D12_RANGE no_reads{0, 0};
  if (FAILED(lease.staging->Map(0, &no_reads, &data))) return false;
  auto* start = static_cast<std::uint8_t*>(data) + lease.layout.Offset;
  for (std::size_t y = 0; y < frame.height; ++y)
    std::memcpy(start + y * lease.layout.Footprint.RowPitch, frame.pixels.data() + y * stride, stride);
  lease.staging->Unmap(0, nullptr);
  return true;
}

void produce(ID3D12GraphicsCommandList* commands, void* payload) noexcept {
  auto& lease = *static_cast<Lease*>(payload);
  if (!commands || !lease.texture || !lease.staging) {
    ++lease.counts->errors;
    return;
  }
  D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
  src.pResource = lease.staging.Get();
  src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.PlacedFootprint = lease.layout;
  dst.pResource = lease.texture.Get();
  dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  commands->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Transition = {lease.texture.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                        D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
  commands->ResourceBarrier(1, &barrier);
  ++lease.counts->recorded;
}
} // namespace

cgpui::Dx12ExternalImage acquire_dx12(const cgpui::Dx12ImageRequest& request, void* data) noexcept {
  using namespace cgpui;
  auto& source = *static_cast<Source*>(data);
  try {
    const auto packet = source.poll();
    if (packet.status == ExternalImageStatus::pending || packet.status == ExternalImageStatus::closed)
      return {.status = packet.status};
    auto lease = std::make_shared<Lease>();
    if (request.device && packet.frame && upload(*request.device, *packet.frame, packet.fault, *lease)) {
      lease->counts = source.counts;
      ++lease->counts->created;
      return {.status = ExternalImageStatus::record, .texture = lease->texture.Get(),
              .lease = lease, .produce = produce};
    }
  } catch (...) {
    // No exception may cross the noexcept provider boundary.
  }
  ++source.counts->errors;
  return {.status = ExternalImageStatus::closed};
}

} // namespace lab::external
#endif
