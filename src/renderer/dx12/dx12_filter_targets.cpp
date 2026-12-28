#include "dx12_filter_internal.hpp"
#include "../filter_image_observer_internal.hpp"
#include "dx12_offscreen_texture_internal.hpp"
#include "dx12_state_internal.hpp"

namespace cgpui {
namespace {
Result<void> texture(Dx12State& state, const ImageFilter& filter, detail::FilterImage kind,
                     Dx12NativeTexture& target) {
  const auto source = kind == detail::FilterImage::source ? Dx12OffscreenSource::upload :
                                                           Dx12OffscreenSource::render;
  if (auto ok = dx12_allocate_offscreen_texture(state, filter.width, filter.height, source, target); !ok)
    return ok;
  if (auto* observer = detail::FilterImageObserver::current)
    observer->native_texture(kind, target.resource.Get());
  return {};
}
} // namespace

Result<void> dx12_allocate_filter_targets(Dx12State& state, Dx12FilterTarget& target, const ImageFilter& filter) {
  if (auto ok = texture(state, filter, detail::FilterImage::source, target.source); !ok) return ok;
  if (auto ok = texture(state, filter, detail::FilterImage::scratch, target.scratch); !ok) return ok;
  if (auto ok = texture(state, filter, detail::FilterImage::output, target.output); !ok) return ok;
  auto& device = *state.device.Get();
  D3D12_DESCRIPTOR_HEAP_DESC rtvs{};
  rtvs.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  rtvs.NumDescriptors = 2;
  auto hr = device.CreateDescriptorHeap(&rtvs, IID_PPV_ARGS(&target.rtvs));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "filter render target descriptors"));
  target.horizontal = target.rtvs->GetCPUDescriptorHandleForHeapStart();
  target.vertical = target.horizontal;
  target.vertical.ptr += device.GetDescriptorHandleIncrementSize(rtvs.Type);
  device.CreateRenderTargetView(target.scratch.resource.Get(), nullptr, target.horizontal);
  device.CreateRenderTargetView(target.output.resource.Get(), nullptr, target.vertical);
  return {};
}

} // namespace cgpui
