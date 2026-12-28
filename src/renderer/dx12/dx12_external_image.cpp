#include "dx12_native_pass_internal.hpp"
#include "dx12_producer_internal.hpp"
#include "dx12_command_observation_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"

#include <utility>

namespace cgpui {
namespace {
Result<void> validate(const Dx12State& state, const NativePass& pass, const Dx12ExternalImage& image) {
  if (auto ok = detail::ExternalSubmission::validate(image); !ok) return ok;
  if (!image.texture) return {}; // pending or closed
  Dx12Ptr<IUnknown> actual, expected;
  if (FAILED(image.texture->GetDevice(IID_PPV_ARGS(&actual))) || FAILED(state.device.As(&expected)) ||
      actual.Get() != expected.Get())
    return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image belongs to another device"});
  if (image.fence) {
    Dx12Ptr<IUnknown> owner;
    if (FAILED(image.fence->GetDevice(IID_PPV_ARGS(&owner))) || owner.Get() != expected.Get())
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image fence belongs to another device"});
  }
  const auto desc = image.texture->GetDesc();
  if (desc.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || desc.Width != pass.width ||
      desc.Height != pass.height || desc.DepthOrArraySize != 1 || desc.MipLevels != 1 ||
      desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM || desc.SampleDesc.Count != 1 ||
      desc.SampleDesc.Quality || (desc.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))
    return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image is not a matching RGBA8 SRV"});
  for (const auto& target : state.targets)
    if (target.Get() == image.texture)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image aliases a swapchain target"});
  const auto& frame = state.texture_renderer->native_passes;
  if (frame) {
    for (const auto& slot : frame->targets)
      if (slot.output.resource.Get() == image.texture)
        return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image aliases another target"});
    for (const auto& other : frame->pending)
      if (other.texture == image.texture)
        return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image appears twice"});
  }
  return {};
}
} // namespace

Dx12ExternalCleanup::~Dx12ExternalCleanup() {
  // No command references these candidates. Leases for recorded imports
  // have already moved to their slots and survive failed presents as well.
  if (auto& frame = state.texture_renderer->native_passes) frame->pending = {};
  if (auto& device = state.texture_renderer->native_device) device->discard();
}

Result<void> dx12_acquire_external_images(Dx12State& state, std::span<const NativePass::Handle> passes) {
  auto& frame = state.texture_renderer->native_passes;
  Dx12Producer producer{state.device.Get(), state.texture_renderer->producer_queue};
  for (std::size_t i = 0; i < passes.size(); ++i) {
    const auto& pass = *passes[i];
    if (!detail::ExternalSubmission::external(pass)) continue;
    auto image = detail::ExternalSubmission::acquire(pass, Dx12ImageRequest{
        .device = state.device.Get(), .width = pass.width, .height = pass.height, .producer = &producer});
    if (auto ok = validate(state, pass, image); !ok) return ok;
    if (!image.texture) continue;
    if (!frame) frame = std::make_unique<Dx12NativePassFrame>();
    frame->pending[i] = std::move(image);
  }
  // Retain every handle through batch alias validation, even when a
  // publication might still be waiting for its producer's completion.
  if (frame) {
    for (auto& image : frame->pending) {
      if (detail::ExternalSubmission::waiting(image)) image = {};
      if (!image.fence) continue;
      const auto reached = image.fence->GetCompletedValue();
      if (reached == UINT64_MAX)
        return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 external image fence returned UINT64_MAX"});
      if (reached < image.value) image = {};
    }
  }
  return {};
}

Result<void> dx12_prepare_external_image(Dx12State& state, Dx12NativePassTarget& slot,
                                          const NativePass::Handle& pass, Dx12ExternalImage&& image) {
  auto srv = state.srv_pool->allocate(*state.device.Get(), 1);
  if (!srv) return std::unexpected(srv.error());
  D3D12_SHADER_RESOURCE_VIEW_DESC view{};
  view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.Texture2D.MipLevels = 1;
  state.device->CreateShaderResourceView(image.texture, &view, srv->cpu());
  dx12_observe_command(state, {.kind = Dx12CommandEventKind::descriptor_write,
      .object = image.texture, .object2 = srv->heap(), .a = srv->cpu().ptr, .b = srv->gpu().ptr});
  // No framework texture or extra resource reference: the provider lease
  // owns the image and any upload resources used by its inline producer.
  slot.pass = pass;
  slot.external = std::move(image);
  slot.output.srv = std::move(*srv);
  return {};
}

void dx12_record_external_image(ID3D12GraphicsCommandList& commands, const Dx12ExternalImage& image) {
  if (image.status != ExternalImageStatus::record) return; // ready is already in PS_RESOURCE
  image.produce(&commands, image.lease.get());
  commands.ClearState(nullptr);
}

} // namespace cgpui
