#include "dx12_filter_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"
#include "../mesh_submission_internal.hpp"
#include "../planning/filter_slots_internal.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {
using Requests = std::array<ImageFilter::Handle, detail::max_frame_filters>;

Result<std::size_t> collect(const Dx12State& state, std::span<const Dx12DrawCommand> draws,
                            Requests& requests) {
  std::size_t count = 0;
  std::uint64_t pixels = 0;
  for (const auto& command : draws) {
    const auto* draw = std::get_if<Dx12TexturedDraw>(&command.payload);
    if (!draw || draw->vertices.empty()) continue;
    if (!draw->filter && !(draw->mesh && draw->mesh->sampled())) continue;
    if (!resolve_clip_stack_scissor({state.width, state.height}, draw->clip_rect, {}).visible) continue;
    auto filter = draw->filter ? draw->filter : detail::mesh_chain(draw->mesh).filter;
    if (!filter) continue;
    const auto seen = std::span{requests}.first(count);
    if (std::ranges::find(seen, filter) != seen.end()) continue;
    pixels += std::uint64_t(filter->width) * filter->height;
    if (count == requests.size() || pixels > detail::max_filter_pixels)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 filter target budget exceeded"});
    requests[count++] = std::move(filter);
  }
  return count;
}
} // namespace

Result<void> dx12_validate_filter_budget(const Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests requests{};
  if (auto count = collect(state, draws, requests); !count) return std::unexpected(count.error());
  return {};
}

Result<void> dx12_record_filter_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Requests requests{};
  auto count = collect(state, draws, requests);
  if (!count) return std::unexpected(count.error());
  auto& frame = state.texture_renderer->filters;
  if (!*count) {
    frame.reset();
    return {};
  }
  if (!frame) frame = std::make_unique<Dx12FilterFrame>();
  // The parent list is reset and the queue idle. A submitted slot ended
  // with all three images readable. An abandoned list proves no such thing.
  // Drop obsolete sizes first so replacements stay inside the frame budget.
  detail::order_filter_slots(frame->targets, std::span{requests}.first(*count), [](const Dx12FilterTarget& target) {
    return detail::FilterSlotView{target.submitted ? target.width : 0U, target.height, target.filter};
  });
  for (std::size_t i = 0; i < frame->targets.size(); ++i) {
    auto& target = frame->targets[i];
    if (!target.submitted || i >= *count || target.width != requests[i]->width ||
        target.height != requests[i]->height)
      target = Dx12FilterTarget{};
  }
  if (auto ok = dx12_create_filter_pipeline(state, *frame, *requests[0]); !ok) return ok;
  for (std::size_t i = 0; i < *count; ++i) {
    const auto& filter = requests[i];
    auto& target = frame->targets[i];
    if (!target.submitted) {
      if (auto ok = dx12_allocate_filter_targets(state, target, *filter); !ok) return ok;
      target.width = filter->width;
      target.height = filter->height;
    }
    if (auto ok = dx12_record_filter(state, *frame, target, *filter); !ok) return ok;
    target.filter = filter;
  }
  return {};
}

Result<Dx12NativeTexture*> dx12_filter_texture(Dx12State& state, const ImageFilter::Handle& filter) {
  if (const auto& frame = state.texture_renderer->filters) {
    for (auto& target : frame->targets)
      if (target.filter.lock() == filter) return &target.output;
  }
  return std::unexpected(dx12_error(E_UNEXPECTED, "missing filter output"));
}

void dx12_publish_filter_passes(Dx12State& state) noexcept {
  if (const auto& frame = state.texture_renderer->filters) {
    for (auto& target : frame->targets) {
      if (auto filter = target.filter.lock()) {
        target.submitted = true;
        detail::FilterSubmission::record_render(*filter);
      }
    }
  }
}

} // namespace cgpui
