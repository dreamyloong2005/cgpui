#include "dx12_compute_internal.hpp"
#include "dx12_buffers_internal.hpp"
#include "dx12_offscreen_texture_internal.hpp"
#include "dx12_state_internal.hpp"
#include "../compute_resource_observer_internal.hpp"

#include <cstring>
#include <utility>

namespace cgpui {

Result<void> dx12_allocate_compute_resources(Dx12State& state, Dx12ComputeTarget& slot,
                                             const ComputePass& pass) {
  auto& device = *state.device.Get();
  Dx12ComputeTarget next;
  next.width = pass.width;
  next.height = pass.height;
  next.input_count = static_cast<UINT>(pass.input.size());
  next.output_count = pass.output_count;
  const auto sum_bytes = next.output_count * sizeof(std::uint32_t);
  auto input = dx12_create_buffer(device, next.input_count * sizeof(std::uint32_t) + sum_bytes,
                                  D3D12_HEAP_TYPE_UPLOAD);
  if (!input) return std::unexpected(input.error());
  next.input = std::move(*input);
  auto sums = dx12_create_uav_buffer(device, sum_bytes);
  if (!sums) return std::unexpected(sums.error());
  next.sums = std::move(*sums);

  if (auto ok = dx12_allocate_offscreen_texture(state, next.width, next.height,
          Dx12OffscreenSource::sampled_target, next.output); !ok) return ok;
  D3D12_DESCRIPTOR_HEAP_DESC view{};
  view.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  view.NumDescriptors = 1;
  const auto hr = device.CreateDescriptorHeap(&view, IID_PPV_ARGS(&next.rtv));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute output RTV"));
  device.CreateRenderTargetView(next.output.resource.Get(), nullptr, next.rtv->GetCPUDescriptorHandleForHeapStart());

  slot = std::move(next);
  if (auto* observer = detail::ComputeResourceObserver::current) {
    observer->native_texture(detail::ComputeResource::input, slot.input.Get());
    observer->native_texture(detail::ComputeResource::sums, slot.sums.Get());
    observer->native_texture(detail::ComputeResource::output, slot.output.resource.Get());
  }
  return {};
}

Result<void> dx12_upload_compute_input(Dx12ComputeTarget& target, const ComputePass& pass) {
  // The parent DIRECT reset and fence precede any CPU reuse of this upload.
  // The compute SRV and zero-copy source are both legal in GENERIC_READ.
  void* mapped = nullptr;
  constexpr D3D12_RANGE no_reads{0, 0};
  const auto hr = target.input->Map(0, &no_reads, &mapped);
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "compute input mapping"));
  const auto bytes = pass.input.size() * sizeof(std::uint32_t);
  std::memcpy(mapped, pass.input.data(), bytes);
  std::memset(static_cast<std::byte*>(mapped) + bytes, 0, pass.output_count * sizeof(std::uint32_t));
  target.input->Unmap(0, nullptr);
  if (auto* observer = detail::ComputeResourceObserver::current) observer->input_uploaded(bytes);
  return {};
}

} // namespace cgpui
