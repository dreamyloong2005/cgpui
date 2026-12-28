#include "dx12_mesh_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"
#include "../mesh_image_observer_internal.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"

#include <algorithm>

namespace cgpui {
namespace {
using Requests = std::array<MeshPass::Handle, detail::max_frame_meshes>;
using Assignments = std::array<Dx12MeshTarget*, detail::max_frame_meshes>;

Result<std::span<const MeshPass::Handle>> collect(const Dx12State& state,
    std::span<const Dx12DrawCommand> draws, Requests& storage) {
  std::size_t count = 0;
  std::uint64_t pixels = 0;
  for (const auto& command : draws) {
    const auto* draw = std::get_if<Dx12TexturedDraw>(&command.payload);
    if (!draw || !draw->mesh || draw->vertices.empty()) continue;
    if (!resolve_clip_stack_scissor({state.width, state.height}, draw->clip_rect, {}).visible) continue;
    // Appending each unseen prefix before its consumer yields one ordered
    // list even for shared inputs or roots also drawn directly by the UI.
    const auto chain = detail::mesh_chain(draw->mesh);
    for (const auto& mesh : chain.ordered()) {
      const auto seen = std::span{storage}.first(count);
      if (std::ranges::find(seen, mesh) != seen.end()) continue;
      if (mesh->program->dxil_vertex().empty())
        return std::unexpected(Error{ErrorCode::unsupported_platform, "Missing DX12 mesh target"});
      pixels += std::uint64_t(mesh->width) * mesh->height;
      if (count == storage.size() || pixels > detail::max_mesh_pixels)
        return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 mesh target budget exceeded"});
      storage[count++] = mesh;
    }
  }
  return std::span<const MeshPass::Handle>{storage}.first(count);
}

bool compatible(const Dx12MeshTarget& target, const MeshPass& mesh) {
  // Clear values are part of D3D12's optimized attachment allocation.
  const auto& a = target.clear;
  const auto& b = mesh.clear;
  return target.width == mesh.width && target.height == mesh.height &&
         a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

Result<void> reserve(Dx12State& state, Dx12MeshFrame& frame, std::span<const MeshPass::Handle> meshes,
                     Assignments& assigned) {
  for (auto& slot : frame.targets) slot.active = false;
  // Protect exact hits across reordering before offering a compatible
  // attachment to a different pass. Only submitted color can be reused.
  for (const bool exact : {true, false}) {
    for (std::size_t i = 0; i < meshes.size(); ++i) {
      if (assigned[i]) continue;
      for (auto& slot : frame.targets) {
        if (slot.active) continue;
        if (exact ? slot.source.lock() != meshes[i] : !compatible(slot, *meshes[i])) continue;
        if (!exact) slot.source = meshes[i];
        // S5 reuses attachment storage, never the prior frame's pixels.
        if (!exact || meshes[i]->sampled()) slot.submitted = false;
        slot.active = true;
        assigned[i] = &slot;
        break;
      }
    }
  }
  // The old queue fence and parent reset permit retiring unused SRV
  // leases now. Drop obsolete extents before allocating replacements.
  for (auto& slot : frame.targets)
    if (!slot.active && slot.width) slot = Dx12MeshTarget{};
  for (std::size_t i = 0; i < meshes.size(); ++i) {
    if (assigned[i]) continue;
    auto slot = std::ranges::find(frame.targets, false, &Dx12MeshTarget::active);
    if (slot == frame.targets.end()) return std::unexpected(dx12_error(E_UNEXPECTED, "mesh target capacity"));
    const auto& mesh = meshes[i];
    auto allocated = dx12_allocate_depth_target(state, *slot, mesh->width, mesh->height, mesh->clear);
    if (!allocated) return allocated;
    if (auto* observer = detail::MeshImageObserver::current) {
      observer->native_texture(detail::MeshImage::color, slot->color.resource.Get());
      observer->native_texture(detail::MeshImage::depth, slot->depth.Get());
    }
    slot->source = mesh;
    slot->active = true;
    assigned[i] = &*slot;
  }
  return {};
}
} // namespace

Result<void> dx12_validate_mesh_budget(const Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests storage{};
  if (auto valid = collect(state, draws, storage); !valid) return std::unexpected(valid.error());
  return {};
}

Result<void> dx12_record_mesh_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests storage{};
  auto meshes = collect(state, draws, storage);
  if (!meshes) return std::unexpected(meshes.error());
  auto& frame = state.texture_renderer->meshes;
  if (meshes->empty()) {
    frame.reset();
    return {};
  }
  if (!frame) frame = std::make_unique<Dx12MeshFrame>();
  dx12_reserve_mesh_pipelines(*frame, *meshes);
  Assignments assigned{};
  if (auto ok = reserve(state, *frame, *meshes, assigned); !ok) return ok;
  // Slot order follows previous frames, not necessarily the current graph.
  for (std::size_t i = 0; i < meshes->size(); ++i) {
    const auto& slot = *assigned[i];
    if (slot.submitted) continue;
    if (auto ok = dx12_record_mesh(state, *frame, slot, *(*meshes)[i]); !ok) return ok;
  }
  return {};
}

Result<Dx12NativeTexture*> dx12_mesh_texture(Dx12State& state, const MeshPass::Handle& mesh) {
  if (const auto& frame = state.texture_renderer->meshes) {
    for (auto& slot : frame->targets)
      if (slot.active && slot.source.lock() == mesh) return &slot.color;
  }
  return std::unexpected(dx12_error(E_UNEXPECTED, "missing mesh output"));
}

void dx12_publish_mesh_passes(Dx12State& state) noexcept {
  if (const auto& frame = state.texture_renderer->meshes) {
    for (auto& slot : frame->targets) {
      if (!slot.active) continue;
      if (const auto mesh = slot.source.lock()) {
        if (slot.submitted) detail::MeshSubmission::record_reuse(*mesh);
        else detail::MeshSubmission::record_render(*mesh);
        slot.submitted = true;
      }
    }
  }
}

} // namespace cgpui
