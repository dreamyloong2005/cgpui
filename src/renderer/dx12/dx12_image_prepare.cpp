#include "dx12_image_batch_internal.hpp"
#include "dx12_image_resolve_internal.hpp"
#include "dx12_image_request_validation_internal.hpp"
#include "dx12_image_cache_internal.hpp"
#include "dx12_scene_internal.hpp"
#include "dx12_filter_internal.hpp"
#include "dx12_mesh_internal.hpp"
#include "dx12_compute_internal.hpp"
#include "dx12_native_pass_internal.hpp"
#include "dx12_state_internal.hpp"
#include <utility>

namespace cgpui {
namespace {
void note_usage(Dx12OffscreenUsage& usage, const Dx12TexturedDraw& image) {
  usage.scenes = usage.scenes || image.scene;
  usage.filters = usage.filters || image.filter;
  usage.meshes = usage.meshes || image.mesh;
  usage.computes = usage.computes || image.compute;
  usage.native_passes = usage.native_passes || image.native_pass;
  if (image.mesh && image.mesh->sampled() && !(usage.filters && usage.computes)) {
    const auto chain = detail::mesh_chain(image.mesh);
    usage.filters = usage.filters || chain.filter;
    usage.computes = usage.computes || chain.compute;
  }
}

Result<void> validate_budgets(const Dx12State& state, std::span<Dx12DrawCommand> draws, Dx12OffscreenUsage usage) {
  if (usage.scenes) {
    if (auto valid = dx12_validate_scene_budget(state, draws); !valid) return valid;
  }
  if (usage.filters) {
    if (auto valid = dx12_validate_filter_budget(state, draws); !valid) return valid;
  }
  if (usage.meshes) {
    if (auto valid = dx12_validate_mesh_budget(state, draws); !valid) return valid;
  }
  if (usage.computes) return dx12_validate_compute_budget(state, draws);
  return {};
}

Result<void> prepare_offscreen(Dx12State& state, std::span<Dx12DrawCommand> draws) {
  Dx12OffscreenUsage usage;
  for (auto& command : draws) {
    if (const auto* image = std::get_if<Dx12TexturedDraw>(&command.payload)) {
      note_usage(usage, *image);
      continue;
    }
    const auto* request = std::get_if<Dx12PendingImageDraw>(&command.payload);
    if (!request || (!request->image.scene && !request->image.filter &&
                     !request->image.mesh && !request->image.compute && !request->image.native_pass)) continue;
    auto resolved = dx12_resolve_image_draw(state, *request);
    if (!resolved) return std::unexpected(resolved.error());
    command.payload = std::get<Dx12TexturedDraw>(std::move(*resolved));
    note_usage(usage, std::get<Dx12TexturedDraw>(command.payload));
  }
  if (auto ok = validate_budgets(state, draws, usage); !ok) return ok;
  if (usage.native_passes) return dx12_bind_native_passes(state, draws);
  return {};
}
} // namespace

bool Dx12ImageBatch::has_mutations() const noexcept { return !uploads_.empty() || !invalidations_.empty(); }
Result<void> Dx12ImageBatch::prepare(Dx12State& state, std::span<Dx12DrawCommand> draws) {
  // Drain the frame even on failure. Installed snapshots can take ownership
  // of tight pixels; all other request storage dies before native submission.
  std::vector<ImageAsset> uploads;
  std::vector<ImageAssetId> invalidations;
  uploads.swap(uploads_);
  invalidations.swap(invalidations_);
  const auto offscreen = dx12_validate_image_request_identities(draws);
  if (!offscreen) return std::unexpected(offscreen.error());
  if (*offscreen) {
    if (auto valid = prepare_offscreen(state, draws); !valid) return valid;
  }
  for (const auto id : invalidations) state.image_cache->invalidate(id);
  for (auto& image : uploads) {
    if (auto uploaded = state.image_cache->upload(state, std::move(image)); !uploaded) return uploaded;
  }
  for (auto& command : draws) {
    const auto* pending = std::get_if<Dx12PendingImageDraw>(&command.payload);
    if (!pending) continue;
    auto resolved = dx12_resolve_image_draw(state, *pending);
    if (!resolved) return std::unexpected(resolved.error());
    std::visit([&](auto&& payload) { command.payload = std::move(payload); }, std::move(*resolved));
  }
  if (auto valid = dx12_require_resolved_images(draws); !valid) return std::unexpected(valid.error());
  return {};
}
Result<Dx12OffscreenUsage> dx12_require_resolved_images(std::span<const Dx12DrawCommand> draws) {
  Dx12OffscreenUsage usage;
  for (const auto& command : draws) {
    if (std::holds_alternative<Dx12PendingImageDraw>(command.payload))
      return std::unexpected(Error{.code = ErrorCode::invalid_argument,
          .message = "DX12 image request reached submission before resolution"});
    if (const auto* image = std::get_if<Dx12TexturedDraw>(&command.payload)) note_usage(usage, *image);
  }
  return usage;
}
} // namespace cgpui
