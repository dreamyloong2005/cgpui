#include "dx12_native_pass_internal.hpp"
#include "dx12_frame_recovery_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {
using Requests = std::array<NativePass::Handle, detail::max_frame_native_passes>;

Result<std::span<const NativePass::Handle>> collect(const Dx12State& state,
    std::span<const Dx12DrawCommand> draws, Requests& storage) {
  std::size_t count = 0;
  std::uint64_t pixels = 0;
  for (const auto& command : draws) {
    const auto* draw = std::get_if<Dx12TexturedDraw>(&command.payload);
    if (!draw || !draw->native_pass || draw->vertices.empty()) continue;
    if (!resolve_clip_stack_scissor({state.width, state.height}, draw->clip_rect, {}).visible) continue;
    const auto seen = std::span{storage}.first(count);
    if (std::ranges::find(seen, draw->native_pass) != seen.end()) continue;
    const auto& pass = draw->native_pass;
    pixels += std::uint64_t(pass->width) * pass->height;
    if (count == storage.size() || pixels > detail::max_native_pixels)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 native pass target budget exceeded"});
    storage[count++] = pass;
  }
  return std::span<const NativePass::Handle>{storage}.first(count);
}
} // namespace

Result<void> dx12_bind_native_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests storage{};
  auto passes = collect(state, draws, storage);
  if (!passes) return std::unexpected(passes.error());
  if (passes->empty()) return {};
  if (!state.owner_alive)
    return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 native passes require a live renderer"});
  auto& device = state.texture_renderer->native_device;
  if (auto ok = detail::NativeSubmission::bind(*passes, RendererBackend::dx12, device); !ok) return ok;
  auto acquired = dx12_acquire_external_images(state, *passes);
  if (!acquired) {
    // The device can disappear inside a provider poll, after admission.
    // Recheck it only after the poll's temporary COM references are gone.
    // A bad publication alone must never poison or rebuild a live device.
    if (auto live = dx12_check_frame_removal(state); !live) return live;
  }
  return acquired;
}

Result<void> dx12_record_native_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests storage{};
  auto passes = collect(state, draws, storage);
  if (!passes) return std::unexpected(passes.error());
  auto& frame = state.texture_renderer->native_passes;
  if (passes->empty()) {
    if (auto& device = state.texture_renderer->native_device) device->prepare({});
    frame.reset();
    return {};
  }
  if (!frame) frame = std::make_unique<Dx12NativePassFrame>();
  std::array<Dx12NativePassTarget*, detail::max_frame_native_passes> assigned{};
  // The previous fence and DIRECT reset permit retirement here. Preserve
  // exact matches across draw reordering before reusing matching extents.
  for (bool exact : {true, false}) {
    for (std::size_t i = 0; i < passes->size(); ++i) {
      if (assigned[i]) continue;
      if (frame->pending[i].texture) continue; // Import by SRV, never reuse a framework RTV.
      const auto& pass = (*passes)[i];
      for (auto& slot : frame->targets) {
        if (!slot.rtv || std::ranges::find(assigned, &slot) != assigned.end()) continue;
        if (exact ? slot.pass != pass : slot.pass->width != pass->width || slot.pass->height != pass->height)
          continue;
        slot.pass = pass;
        assigned[i] = &slot;
        break;
      }
    }
  }
  for (auto& slot : frame->targets)
    if (std::ranges::find(assigned, &slot) == assigned.end()) slot = Dx12NativePassTarget{};
  // Reserve every target before invoking any external recorder.
  for (std::size_t i = 0; i < passes->size(); ++i) {
    if (assigned[i]) continue;
    auto slot = std::ranges::find_if(frame->targets, [](const auto& target) { return !target.pass; });
    if (slot == frame->targets.end()) return std::unexpected(dx12_error(E_UNEXPECTED, "native pass capacity"));
    if (frame->pending[i].texture) {
      if (auto ok = dx12_prepare_external_image(state, *slot, (*passes)[i], std::move(frame->pending[i])); !ok)
        return ok;
    } else if (auto ok = dx12_allocate_native_pass_target(state, *slot, (*passes)[i]); !ok) return ok;
    assigned[i] = &*slot;
  }
  // No inherited PSO, predication, heaps or bindings from engine passes.
  state.commands->ClearState(nullptr);
  for (std::size_t i = 0; i < passes->size(); ++i) {
    const auto& slot = *assigned[i];
    if (slot.external.texture) dx12_record_external_image(*state.commands.Get(), slot.external);
    else dx12_record_native_pass(state, slot);
  }
  return {};
}

Result<Dx12NativeTexture*> dx12_native_pass_texture(Dx12State& state, const NativePass::Handle& pass) {
  if (const auto& frame = state.texture_renderer->native_passes)
    for (auto& slot : frame->targets)
      if (slot.pass == pass) return &slot.output;
  return std::unexpected(dx12_error(E_UNEXPECTED, "missing native pass output"));
}

} // namespace cgpui
