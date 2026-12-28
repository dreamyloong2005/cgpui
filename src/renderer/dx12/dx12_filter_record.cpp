#include "dx12_filter_internal.hpp"
#include "dx12_resource_transition_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_upload_frame_internal.hpp"
#include "../filter_image_observer_internal.hpp"

namespace cgpui {
namespace {
Result<void> stage(Dx12State& state, const ImageFilter& filter, ID3D12Resource& source) {
  if (auto valid = dx12_validate_texture_upload_state(state); !valid) return valid;
  const Dx12TextureSourceView pixels{filter.width, filter.height, filter.width * 4,
      DXGI_FORMAT_R8G8B8A8_UNORM, filter.rgba};
  const auto upload = state.texture_uploads->upload_view(*state.device.Get(), pixels);
  if (!upload) return std::unexpected(upload.error());
  if (auto* observer = detail::FilterImageObserver::current) observer->input_staged(filter.rgba.size());
  D3D12_TEXTURE_COPY_LOCATION from{};
  from.pResource = upload->resource;
  from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  from.PlacedFootprint = upload->footprint;
  D3D12_TEXTURE_COPY_LOCATION to{};
  to.pResource = &source;
  to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  state.commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  dx12_transition(*state.commands.Get(), source,
                  D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  return {};
}

void pass(ID3D12GraphicsCommandList& commands, const Dx12SrvAllocation& input,
          D3D12_CPU_DESCRIPTOR_HANDLE rtv, ID3D12Resource& output, const detail::FilterConstants& constants) {
  static_assert(sizeof(constants) == 4 * sizeof(UINT));
  ID3D12DescriptorHeap* heaps[]{input.heap()};
  commands.SetDescriptorHeaps(1, heaps);
  commands.SetGraphicsRoot32BitConstants(0, 4, &constants, 0);
  commands.SetGraphicsRootDescriptorTable(1, input.gpu());
  commands.OMSetRenderTargets(1, &rtv, FALSE, nullptr);
  commands.DrawInstanced(3, 1, 0, 0);
  commands.OMSetRenderTargets(0, nullptr, FALSE, nullptr);
  dx12_transition(commands, output, D3D12_RESOURCE_STATE_RENDER_TARGET,
                  D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}
} // namespace

Result<void> dx12_record_filter(Dx12State& state, const Dx12FilterFrame& frame,
                               Dx12FilterTarget& target, const ImageFilter& filter) {
  auto& commands = *state.commands.Get();
  const bool reused = target.submitted;
  target.submitted = false; // re-arm only after ExecuteCommandLists
  if (!reused || target.filter.lock().get() != &filter) {
    if (reused) dx12_transition(commands, *target.source.resource.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    if (auto ok = stage(state, filter, *target.source.resource.Get()); !ok) return ok;
  }
  if (reused) {
    for (const auto* attachment : {&target.scratch, &target.output})
      dx12_transition(commands, *attachment->resource.Get(),
                      D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
  }
  const D3D12_VIEWPORT viewport{0, 0, float(filter.width), float(filter.height), 0, 1};
  const D3D12_RECT scissor{0, 0, LONG(filter.width), LONG(filter.height)};
  commands.RSSetViewports(1, &viewport);
  commands.RSSetScissorRects(1, &scissor);
  commands.SetPipelineState(frame.pipeline.Get());
  commands.SetGraphicsRootSignature(frame.root.Get());
  commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  pass(commands, target.source.srv, target.horizontal, *target.scratch.resource.Get(),
       detail::FilterSubmission::constants(filter, false));
  pass(commands, target.scratch.srv, target.vertical, *target.output.resource.Get(),
       detail::FilterSubmission::constants(filter, true));
  return {};
}

} // namespace cgpui
