#include "dx12_scene_internal.hpp"
#include "dx12_geometry_upload_frame_internal.hpp"
#include "dx12_state_internal.hpp"
#include "cgpui/renderer/scene_pass.hpp"

namespace cgpui {

Result<void> dx12_record_scene(Dx12State& state, const Dx12SceneCache& cache,
                              const Dx12SceneTarget& target, const ScenePass& scene,
                              const Dx12SrvAllocation& atlas) {
  const auto vertices = dx12_upload_geometry(state, scene.vertices.data(),
      scene.vertices.size() * sizeof(SceneVertex));
  if (!vertices) return std::unexpected(vertices.error());
  const auto indices = dx12_upload_geometry(state, scene.indices.data(),
      scene.indices.size() * sizeof(std::uint32_t));
  if (!indices) return std::unexpected(indices.error());

  auto& commands = *state.commands.Get();
  dx12_begin_depth_pass(commands, target);
  commands.SetPipelineState(cache.pipeline.Get());
  commands.SetGraphicsRootSignature(cache.root.Get());
  commands.SetGraphicsRoot32BitConstants(0, 16, scene.clip_from_world.data(), 0);
  ID3D12DescriptorHeap* heaps[]{atlas.heap()};
  commands.SetDescriptorHeaps(1, heaps);
  commands.SetGraphicsRootDescriptorTable(1, atlas.gpu());
  commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  const D3D12_VERTEX_BUFFER_VIEW vb{vertices->address, vertices->size, sizeof(SceneVertex)};
  const D3D12_INDEX_BUFFER_VIEW ib{indices->address, indices->size, DXGI_FORMAT_R32_UINT};
  commands.IASetVertexBuffers(0, 1, &vb);
  commands.IASetIndexBuffer(&ib);
  commands.DrawIndexedInstanced(static_cast<UINT>(scene.indices.size()), 1, 0, 0, 0);
  dx12_end_depth_pass(commands, target);
  return {};
}

} // namespace cgpui
