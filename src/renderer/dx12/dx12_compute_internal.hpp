#pragma once

#include "dx12_draw_commands_internal.hpp"
#include "dx12_texture_realization_internal.hpp"
#include "../compute_submission_internal.hpp"

#include <array>
#include <span>

namespace cgpui {

struct Dx12ComputeTarget {
  std::weak_ptr<const ComputePass> source;
  UINT width = 0, height = 0, input_count = 0, output_count = 0;
  bool active = false;
  // Root descriptors bind only buffers. The input upload has an immutable
  // zero suffix for resetting the sums before each dispatch.
  Dx12Ptr<ID3D12Resource> input, sums;
  Dx12NativeTexture output;
  Dx12Ptr<ID3D12DescriptorHeap> rtv;
};

struct Dx12ComputePipeline {
  std::weak_ptr<const ComputeProgram> program;
  Dx12Ptr<ID3D12PipelineState> dispatch, display;
};

struct Dx12ComputeFrame {
  Dx12Ptr<ID3D12RootSignature> dispatch_root, display_root;
  std::array<Dx12ComputePipeline, detail::max_frame_computes> pipelines;
  std::array<Dx12ComputeTarget, detail::max_frame_computes> targets;
};
void dx12_prune_compute_pipelines(Dx12ComputeFrame&, std::span<const ComputePass::Handle>);

Result<void> dx12_allocate_compute_resources(Dx12State&, Dx12ComputeTarget&, const ComputePass&);
Result<void> dx12_upload_compute_input(Dx12ComputeTarget&, const ComputePass&);
Result<const Dx12ComputePipeline*> dx12_compute_pipeline(Dx12State&, Dx12ComputeFrame&,
                                                        const ComputeProgram::Handle&);
void dx12_record_compute(ID3D12GraphicsCommandList&, const Dx12ComputeFrame&, const Dx12ComputePipeline&,
                         const Dx12ComputeTarget&, const ComputePass&);

Result<void> dx12_validate_compute_budget(const Dx12State&, std::span<const Dx12DrawCommand>);
Result<void> dx12_record_compute_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<Dx12NativeTexture*> dx12_compute_texture(Dx12State&, const ComputePass::Handle&);
void dx12_publish_compute_passes(Dx12State&) noexcept;

} // namespace cgpui
