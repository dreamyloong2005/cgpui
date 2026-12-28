#include "vulkan_frame_batches_internal.hpp"

#include "../planning/command_batch_internal.hpp"

namespace cgpui {

std::vector<RendererCommandBatch> vulkan_build_frame_batches(
    std::span<const VulkanFrameDrawOrderEntry> order, const VulkanFrameBatchSources& sources) {
  // Grouping by primitive first would merge rectangles on opposite sides of an effect.
  std::vector<RendererCommandBatch> batches;
  batches.reserve(order.size());
  for (const auto& [kind, index] : order) {
    const auto append = [&](const auto& draw) {
      renderer_plan_append_command_batch(batches,
          {kind, draw.clip_rect, draw.clip_stack, draw.composition_stack, draw.metadata}, index);
    };
    using Kind = RendererPrimitiveKind;
    switch (kind) {
      case Kind::solid_rect: append(sources.rects[index]); break;
      case Kind::rounded_rect: append(sources.rounded[index]); break;
      case Kind::effect: append(sources.effects[index].fallback); break;
      case Kind::box_shadow: append(sources.shadows[index]); break;
      case Kind::backdrop_blur: append(sources.backdrops[index]); break;
      case Kind::text: append(sources.text[index]); break;
      case Kind::text_selection: append(sources.selections[index]); break;
      case Kind::text_caret: append(sources.carets[index]); break;
      case Kind::image: append(sources.images[index]); break;
    }
  }
  return batches;
}

} // namespace cgpui
