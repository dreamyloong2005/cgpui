#pragma once

#include "dx12_draw_commands_internal.hpp"
#include "dx12_texture_realization_internal.hpp"
#include "../filter_submission_internal.hpp"

#include <array>
#include <span>

namespace cgpui {

// Three disjoint one-mip resources. Only the last may be sampled by UI
// or a mesh. The input belongs to the draw, not the native device.
struct Dx12FilterTarget {
  std::weak_ptr<const ImageFilter> filter;
  UINT width = 0, height = 0;
  bool submitted = false;
  Dx12NativeTexture source, scratch, output;
  Dx12Ptr<ID3D12DescriptorHeap> rtvs;
  D3D12_CPU_DESCRIPTOR_HANDLE horizontal{}, vertical{};
};

struct Dx12FilterFrame {
  Dx12Ptr<ID3D12RootSignature> root;
  Dx12Ptr<ID3D12PipelineState> pipeline;
  std::array<Dx12FilterTarget, detail::max_frame_filters> targets;
};

Result<void> dx12_create_filter_pipeline(Dx12State&, Dx12FilterFrame&, const ImageFilter&);
Result<void> dx12_allocate_filter_targets(Dx12State&, Dx12FilterTarget&, const ImageFilter&);
Result<void> dx12_record_filter(Dx12State&, const Dx12FilterFrame&, Dx12FilterTarget&, const ImageFilter&);

// Preflight runs before any ordinary image-cache mutation. Recording and
// retirement additionally require the GPU fence and a successful DIRECT reset.
Result<void> dx12_validate_filter_budget(const Dx12State&, std::span<const Dx12DrawCommand>);
Result<void> dx12_record_filter_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<Dx12NativeTexture*> dx12_filter_texture(Dx12State&, const ImageFilter::Handle&);
void dx12_publish_filter_passes(Dx12State&) noexcept;

} // namespace cgpui
