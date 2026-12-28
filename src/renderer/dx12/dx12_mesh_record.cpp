#include "dx12_mesh_internal.hpp"
#include "dx12_compute_internal.hpp"
#include "dx12_filter_internal.hpp"
#include "dx12_geometry_upload_frame_internal.hpp"
#include "dx12_state_internal.hpp"

namespace cgpui {

Result<void> dx12_record_mesh(Dx12State& state, Dx12MeshFrame& frame, const Dx12MeshTarget& target,
                             const MeshPass& mesh) {
  const Dx12SrvAllocation* input = nullptr;
  if (mesh.sampled()) {
    const auto source = mesh.compute_input ? dx12_compute_texture(state, mesh.compute_input)
        : mesh.filter_input ? dx12_filter_texture(state, mesh.filter_input)
                            : dx12_mesh_texture(state, mesh.mesh_input);
    if (!source) return std::unexpected(source.error());
    input = &(*source)->srv;
  }
  auto pipeline = dx12_mesh_pipeline(state, frame, mesh);
  if (!pipeline) return std::unexpected(pipeline.error());
  const auto vertices = dx12_upload_geometry(state, mesh.vertices.data(), mesh.vertices.size() * sizeof(float));
  if (!vertices) return std::unexpected(vertices.error());
  const auto indices = dx12_upload_geometry(state, mesh.indices.data(), mesh.indices.size() * sizeof(std::uint32_t));
  if (!indices) return std::unexpected(indices.error());

  auto& commands = *state.commands.Get();
  dx12_begin_depth_pass(commands, target);
  commands.SetPipelineState(*pipeline);
  commands.SetGraphicsRootSignature(input ? frame.sampled_root.Get() : frame.root.Get());
  static_assert(sizeof(mesh.params) == 64);
  commands.SetGraphicsRoot32BitConstants(0, 16, mesh.params.data(), 0);
  if (input) {
    ID3D12DescriptorHeap* heaps[]{input->heap()};
    commands.SetDescriptorHeaps(1, heaps);
    commands.SetGraphicsRootDescriptorTable(1, input->gpu());
  }
  commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  const D3D12_VERTEX_BUFFER_VIEW vb{vertices->address, vertices->size, mesh.layout.stride};
  const D3D12_INDEX_BUFFER_VIEW ib{indices->address, indices->size, DXGI_FORMAT_R32_UINT};
  commands.IASetVertexBuffers(0, 1, &vb);
  commands.IASetIndexBuffer(&ib);
  for (const auto& range : mesh.ranges)
    commands.DrawIndexedInstanced(range.index_count, 1, range.first_index, 0, 0);
  dx12_end_depth_pass(commands, target);
  return {};
}

} // namespace cgpui
