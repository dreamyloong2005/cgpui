#pragma once

#include "dx12_texture_realization_internal.hpp"
#include <unordered_map>
#include <memory>

namespace cgpui {
namespace detail { struct NativeDevice; }
class Dx12GlyphNative;
struct Dx12SceneCache;
struct Dx12FilterFrame;
struct Dx12MeshFrame;
struct Dx12ComputeFrame;
struct Dx12NativePassFrame;
struct Dx12TextureRenderer {
  Dx12TextureRenderer();
  ~Dx12TextureRenderer();
  std::unique_ptr<Dx12GlyphNative> glyph_native;
  std::unique_ptr<Dx12SceneCache> scenes;
  std::unique_ptr<Dx12FilterFrame> filters;
  std::unique_ptr<Dx12MeshFrame> meshes;
  std::unique_ptr<Dx12ComputeFrame> computes;
  Dx12Ptr<ID3D12CommandQueue> producer_queue;
  std::shared_ptr<detail::NativeDevice> native_device;
  std::unique_ptr<Dx12NativePassFrame> native_passes;
  Dx12Ptr<ID3D12RootSignature> root_signature;
  Dx12Ptr<ID3D12PipelineState> image_pipeline;
  Dx12Ptr<ID3D12PipelineState> text_pipeline;
  Dx12Ptr<ID3D12DescriptorHeap> samplers;
  UINT sampler_stride = 0;
  std::unordered_map<const Dx12Texture*, Dx12NativeTexture> native_textures;
  // Retain CPU snapshots during submission. Native map nodes remain stable on
  // rehash and are pruned only after successful frame-start idle completion.
  // Reuse entries strongly pin immutable image snapshots, hence these nodes AND
  // sole SRV leases. Central native release drops reuse after actual parent P
  // and native G, before this map/pool. Heap ComPtrs alone are not slot pins.
  std::vector<Dx12TextureHandle> retained;
  std::vector<Dx12NativeTexture*> pending_uploads;
};

Result<void> dx12_create_texture_pipeline(Dx12State& state);
Result<void> dx12_create_textured_psos(Dx12State& state);
Result<Dx12NativeTexture*> dx12_prepare_texture(
    Dx12State& state, const Dx12TextureHandle& texture, bool glyph = false);
void dx12_begin_texture_frame(Dx12State& state);
void dx12_commit_texture_uploads(Dx12State& state);
// Requires completed submission or confirmed removal; keeps CPU caches intact.
void dx12_reset_texture_resources(Dx12State& state) noexcept;
} // namespace cgpui
