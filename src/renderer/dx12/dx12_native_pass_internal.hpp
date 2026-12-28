#pragma once

#include "dx12_draw_commands_internal.hpp"
#include "dx12_texture_realization_internal.hpp"
#include "../native_submission_internal.hpp"
#include "../external_submission_internal.hpp"

#include <array>
#include <span>

namespace cgpui {

struct Dx12NativePassTarget {
  // The callback may own objects referenced by recorded commands. Release
  // only after completion/removal and parent list reset or destruction.
  NativePass::Handle pass;
  Dx12ExternalImage external{};
  Dx12NativeTexture output;
  Dx12Ptr<ID3D12DescriptorHeap> rtv;
};

struct Dx12NativePassFrame {
  std::array<Dx12NativePassTarget, detail::max_frame_native_passes> targets;
  // Separate from the current GPU leases: a rejected replacement must not
  // disturb any slot until the previous fence and DIRECT reset.
  std::array<Dx12ExternalImage, detail::max_frame_native_passes> pending{};
};

struct Dx12ExternalCleanup {
  Dx12State& state;
  ~Dx12ExternalCleanup();
};

Result<void> dx12_acquire_external_images(Dx12State&, std::span<const NativePass::Handle>);
Result<void> dx12_prepare_external_image(Dx12State&, Dx12NativePassTarget&,
                                          const NativePass::Handle&, Dx12ExternalImage&&);
void dx12_record_external_image(ID3D12GraphicsCommandList&, const Dx12ExternalImage&);

Result<void> dx12_bind_native_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<void> dx12_record_native_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<Dx12NativeTexture*> dx12_native_pass_texture(Dx12State&, const NativePass::Handle&);
Result<void> dx12_allocate_native_pass_target(Dx12State&, Dx12NativePassTarget&, const NativePass::Handle&);
void dx12_record_native_pass(Dx12State&, const Dx12NativePassTarget&);

} // namespace cgpui
