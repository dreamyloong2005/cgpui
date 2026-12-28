#pragma once

#include "dx12_draw_commands_internal.hpp"
#include "dx12_depth_target_internal.hpp"
#include "cgpui/renderer/scene_pass.hpp"
#include <array>
#include <span>

namespace cgpui {

// Owned by a single texture renderer / native device generation. Offscreen
// targets never populate the image or retained CPU texture maps.
struct Dx12SceneTarget : Dx12DepthTarget {
  std::weak_ptr<const ScenePass> source;
  bool active = false, published = false;
};

// Atlas identity survives a change in camera or attachment size. Pending
// copies belong to this command list only and cannot carry over on failure.
struct Dx12SceneAtlas {
  std::weak_ptr<const SceneTexture> source;
  std::weak_ptr<const ScenePass> uploaded_by;
  Dx12Ptr<ID3D12Resource> resource;
  Dx12SrvAllocation srv;
  UINT width = 0, height = 0;
  bool published = false;
};

struct Dx12SceneCache {
  static constexpr unsigned capacity = 8;
  Dx12Ptr<ID3D12RootSignature> root;
  Dx12Ptr<ID3D12PipelineState> pipeline;
  std::array<Dx12SceneTarget, capacity> targets;
  std::array<Dx12SceneAtlas, capacity> atlases;
};

Result<void> dx12_create_scene_pipeline(Dx12State&, Dx12SceneCache&, const ScenePass&);
Result<void> dx12_allocate_scene_target(Dx12State&, Dx12SceneTarget&, const Dx12TexturedDraw&);
void dx12_reserve_scene_atlases(Dx12SceneCache&, std::span<const ScenePass* const>);
Result<const Dx12SrvAllocation*> dx12_prepare_scene_atlas(
    Dx12State&, Dx12SceneCache&, const std::shared_ptr<const ScenePass>&);
Result<void> dx12_record_scene(Dx12State&, const Dx12SceneCache&, const Dx12SceneTarget&,
                              const ScenePass&, const Dx12SrvAllocation&);

// CPU input errors must not enter native frame failure handling.
Result<void> dx12_validate_scene_budget(const Dx12State&, std::span<const Dx12DrawCommand>);

// Requires both the prior GPU fence and a successful DIRECT list reset.
Result<void> dx12_record_scene_passes(Dx12State&, std::span<const Dx12DrawCommand>);
Result<Dx12NativeTexture*> dx12_scene_texture(Dx12State&, const Dx12TexturedDraw&);
void dx12_publish_scene_passes(Dx12State&) noexcept;

} // namespace cgpui
