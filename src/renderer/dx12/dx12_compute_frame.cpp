#include "dx12_compute_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"
#include "../mesh_submission_internal.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {
using Requests = std::array<ComputePass::Handle, detail::max_frame_computes>;

Result<std::span<const ComputePass::Handle>> collect(const Dx12State& state,
    std::span<const Dx12DrawCommand> draws, Requests& out) {
  std::size_t count = 0;
  std::uint64_t pixels = 0, inputs = 0;
  for (const auto& command : draws) {
    const auto* draw = std::get_if<Dx12TexturedDraw>(&command.payload);
    if (!draw || draw->vertices.empty()) continue;
    if (!draw->compute && !(draw->mesh && draw->mesh->sampled())) continue;
    if (!resolve_clip_stack_scissor({state.width, state.height}, draw->clip_rect, {}).visible) continue;
    auto pass = draw->compute ? draw->compute : detail::mesh_chain(draw->mesh).compute;
    if (!pass) continue;
    const auto seen = std::span{out}.first(count);
    if (std::ranges::find(seen, pass) != seen.end()) continue;
    if (pass->program->dxil_compute().empty())
      return std::unexpected(Error{ErrorCode::unsupported_platform, "Missing DX12 compute target"});
    pixels += std::uint64_t(pass->width) * pass->height;
    inputs += pass->input.size();
    if (count == out.size() || pixels > detail::max_compute_pixels ||
        inputs > detail::max_compute_inputs)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 compute target budget exceeded"});
    out[count++] = std::move(pass);
  }
  return std::span<const ComputePass::Handle>{out}.first(count);
}

bool compatible(const Dx12ComputeTarget& target, const ComputePass& pass) {
  return target.width == pass.width && target.height == pass.height &&
      target.input_count == pass.input.size() && target.output_count == pass.output_count;
}
} // namespace

Result<void> dx12_validate_compute_budget(const Dx12State& state,
                                          std::span<const Dx12DrawCommand> draws) {
  Requests requests{};
  if (auto result = collect(state, draws, requests); !result) return std::unexpected(result.error());
  return {};
}

Result<void> dx12_record_compute_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests storage{};
  auto passes = collect(state, draws, storage);
  if (!passes) return std::unexpected(passes.error());
  auto& owner = *state.texture_renderer;
  if (passes->empty()) {
    owner.computes.reset();
    return {};
  }
  if (!owner.computes) owner.computes = std::make_unique<Dx12ComputeFrame>();
  auto& frame = *owner.computes;
  dx12_prune_compute_pipelines(frame, *passes);
  // Preserve uploaded inputs across reordering before offering remaining
  // slots for same-size data/program changes. Only CPU uploads are reused;
  // the compute and display pair is always recorded.
  std::array<Dx12ComputeTarget*, detail::max_frame_computes> assigned{};
  for (auto& target : frame.targets) target.active = false;
  for (bool exact : {true, false}) {
    for (std::size_t i = 0; i < passes->size(); ++i) {
      if (assigned[i]) continue;
      const auto& pass = (*passes)[i];
      for (auto& target : frame.targets) {
        if (target.active) continue;
        if (exact ? target.source.lock() != pass : !compatible(target, *pass)) continue;
        target.active = true;
        assigned[i] = &target;
        break;
      }
    }
  }
  for (auto& target : frame.targets)
    if (!target.active) target = Dx12ComputeTarget{};
  for (std::size_t i = 0; i < passes->size(); ++i) {
    const auto& pass = (*passes)[i];
    auto* target = assigned[i];
    if (!target) {
      auto slot = std::ranges::find(frame.targets, false, &Dx12ComputeTarget::active);
      if (slot == frame.targets.end())
        return std::unexpected(dx12_error(E_UNEXPECTED, "compute target capacity"));
      if (auto ok = dx12_allocate_compute_resources(state, *slot, *pass); !ok) return ok;
      target = &*slot;
      target->active = true;
    }
    if (target->source.lock() != pass) {
      if (auto ok = dx12_upload_compute_input(*target, *pass); !ok) return ok;
      target->source = pass;
    }
    auto pipeline = dx12_compute_pipeline(state, frame, pass->program);
    if (!pipeline) return std::unexpected(pipeline.error());
    dx12_record_compute(*state.commands.Get(), frame, **pipeline, *target, *pass);
  }
  return {};
}

Result<Dx12NativeTexture*> dx12_compute_texture(Dx12State& state, const ComputePass::Handle& pass) {
  if (const auto& frame = state.texture_renderer->computes)
    for (auto& target : frame->targets)
      if (target.active && target.source.lock() == pass) return &target.output;
  return std::unexpected(dx12_error(E_UNEXPECTED, "missing compute output"));
}

void dx12_publish_compute_passes(Dx12State& state) noexcept {
  if (const auto& frame = state.texture_renderer->computes) {
    for (const auto& target : frame->targets) {
      if (!target.active) continue;
      if (const auto pass = target.source.lock()) detail::ComputeSubmission::record_dispatch(*pass);
    }
  }
}

} // namespace cgpui
