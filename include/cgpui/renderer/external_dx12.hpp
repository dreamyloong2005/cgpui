#pragma once

#include "cgpui/renderer/external_image.hpp"

struct ID3D12Device;
struct ID3D12Fence;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;

namespace cgpui {

struct Dx12Producer;
struct Dx12ImageRequest {
  ID3D12Device* device;
  std::uint32_t width, height;
  // Borrowed per-pass slot. May be evicted when hidden, always cleared on
  // device retirement. Independent of leases protecting submitted draws.
  std::shared_ptr<void>* cache = nullptr;
  // Opaque callback-only access for the optional dx12_producer.hpp API.
  Dx12Producer* producer = nullptr;
};

// The lease owns the single-sample, single-mip RGBA8 UNORM texture and
// everything referenced by produce. Return it in PIXEL_SHADER_RESOURCE,
// immutable until release. The provider must not retain framework handles.
struct Dx12ExternalImage {
  ExternalImageStatus status = ExternalImageStatus::pending;
  ID3D12Resource* texture = nullptr;
  std::shared_ptr<void> lease;
  void (*produce)(ID3D12GraphicsCommandList*, void*) noexcept = nullptr;
  ExternalImageCompletion completed;
  // Instead of completed, a same-device fence signalled by the writer's
  // queue after the final transition. Keep it in lease. No CPU signalling
  // or rewinds. Values 0 and UINT64_MAX are reserved.
  ID3D12Fence* fence = nullptr;
  std::uint64_t value = 0;
};

using Dx12ImageProvider = Dx12ExternalImage (*)(const Dx12ImageRequest&, void*) noexcept;
[[nodiscard]] Result<NativePass::Handle> make_dx12_external_image(
    ExternalImageDescriptor desc, std::shared_ptr<void> state, Dx12ImageProvider acquire);

} // namespace cgpui
