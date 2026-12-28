#pragma once

#include "dx12_depth_target_internal.hpp"
#include "dx12_draw_commands_internal.hpp"
#include "../mesh_submission_internal.hpp"
#include <array>
#include <span>

namespace cgpui {

struct Dx12MeshTarget : Dx12DepthTarget {
  std::weak_ptr<const MeshPass> source;
  bool active = false;
  bool submitted = false;
};

struct Dx12MeshPipeline {
  std::weak_ptr<const MeshProgram> program;
  MeshLayout layout;
  MeshDepth depth{};
  bool depth_write = false;
  MeshBlend blend{};
  Dx12Ptr<ID3D12PipelineState> pipeline;
};

// Per-device, bounded by distinct visible immutable passes. Several passes
// with different geometry or constants can share the same pipeline.
struct Dx12MeshFrame {
  Dx12Ptr<ID3D12RootSignature> root, sampled_root;
  std::array<Dx12MeshPipeline, detail::max_frame_meshes> pipelines;
  std::array<Dx12MeshTarget, detail::max_frame_meshes> targets;
};

void dx12_reserve_mesh_pipelines(Dx12MeshFrame&, std::span<const MeshPass::Handle>);
Result<ID3D12PipelineState*> dx12_mesh_pipeline(Dx12State&, Dx12MeshFrame&, const MeshPass&);
Result<void> dx12_record_mesh(Dx12State&, Dx12MeshFrame&, const Dx12MeshTarget&, const MeshPass&);

Result<void> dx12_validate_mesh_budget(const Dx12State&, std::span<const Dx12DrawCommand>);
Result<void> dx12_record_mesh_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<Dx12NativeTexture*> dx12_mesh_texture(Dx12State&, const MeshPass::Handle&);
void dx12_publish_mesh_passes(Dx12State&) noexcept;

} // namespace cgpui
