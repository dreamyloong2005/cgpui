#include "vulkan_frame_diagnostic_snapshot_internal.hpp"
#include "vulkan_clip_scissor_internal.hpp"
#include "vulkan_damage_rect_internal.hpp"

#include <algorithm>
#include <array>
#include <ranges>

namespace cgpui {
namespace {

void append_resource(
    std::vector<RendererFrameResource>& resources,
    RendererDrawCounts& counts,
    RendererPrimitiveKind primitive_kind,
    std::size_t command_index,
    std::size_t resource_index) {
  resources.push_back(RendererFrameResource{
      .primitive_kind = primitive_kind,
      .command_index = command_index,
      .resource_index = resource_index,
  });
  renderer_add_draw_count(counts, primitive_kind);
}

// Like the draw cursor, use source order, not the dense index of a
// surviving quad. Clips already include the effective clip stack.
bool recorded(VkExtent2D extent, VkRect2D damage, std::span<const VulkanRoundedRectDrawRange> draws,
              std::size_t command_index) {
  const auto it = std::ranges::lower_bound(draws, command_index, {}, &VulkanRoundedRectDrawRange::source_index);
  if (it == draws.end() || it->source_index != command_index) return false;
  const auto clip = vulkan_resolve_clip_stack_scissor(extent, it->clip_rect, {});
  return clip.visible && (!damage.extent.width || vulkan_intersect_damage(clip.scissor, damage).extent.width);
}

} // namespace

VulkanFrameDiagnosticResources vulkan_build_frame_diagnostic_resources(
    VkExtent2D extent,
    std::span<const VulkanFrameDrawOrderEntry> draw_order,
    std::span<const VulkanRoundedRectDrawRange> solid_draws,
    std::span<const VulkanRoundedRectDrawRange> rounded_draws,
    std::span<const VulkanGlyphAtlasDrawBinding> text_bindings,
    std::span<const std::size_t> submitted_image_indices,
    std::span<const RendererCommandBatch> command_batches,
    std::span<const VulkanRoundedRectDrawRange> box_shadow_draws,
    std::span<const VulkanBackdropBlurPass> backdrop_passes,
    std::span<const VulkanRoundedRectDrawRange> effect_draws,
    std::span<const VulkanFrameDrawOrderEntry> resolved_order,
    VkRect2D damage) {
  VulkanFrameDiagnosticResources result;
  result.planned_resources.reserve(draw_order.size());
  result.submitted_resources.reserve(draw_order.size());
  if (resolved_order.size() != draw_order.size()) resolved_order = draw_order;
  // Batches partition the authored stream into consecutive runs. Count
  // each run once, even if a text command has several atlas bindings.
  std::size_t batch = 0, end = 0;
  bool counted = false;
  for (std::size_t i = 0; i < draw_order.size(); ++i) {
    const auto entry = draw_order[i];
    const auto physical = resolved_order[i];
    while (i >= end && batch < command_batches.size()) {
      end += command_batches[batch++].command_indices.size();
      counted = false;
    }
    const auto submit = [&] {
      ++result.submitted_command_count;
      if (i < end && !counted) {
        ++result.submitted_batch_count;
        counted = true;
      }
    };
    if (entry.primitive_kind == RendererPrimitiveKind::text) {
      const auto before = result.submitted_resources.size();
      const auto runs = std::ranges::equal_range(text_bindings, entry.command_index, {},
                                                &VulkanGlyphAtlasDrawBinding::text_draw_index);
      for (auto it = runs.begin(); it != runs.end(); ++it) {
        const auto index = static_cast<std::size_t>(it - text_bindings.begin());
        append_resource(result.planned_resources, result.planned_draws,
                        entry.primitive_kind, entry.command_index, index);
        if (vulkan_resolve_clip_stack_scissor(extent, it->clip_rect, {}).visible)
          append_resource(result.submitted_resources, result.submitted_draws,
                          entry.primitive_kind, entry.command_index, index);
      }
      if (result.submitted_resources.size() != before) submit();
      continue;
    }

    // A selection and a caret can both have logical command zero. Only
    // their physical slots distinguish them in the merged geometry.
    append_resource(
        result.planned_resources,
        result.planned_draws,
        entry.primitive_kind,
        entry.command_index,
        physical.command_index);
    const bool submitted =
        (entry.primitive_kind == RendererPrimitiveKind::effect &&
         recorded(extent, damage, effect_draws, entry.command_index)) ||
        (physical.primitive_kind == RendererPrimitiveKind::solid_rect &&
         recorded(extent, damage, solid_draws, physical.command_index)) ||
        (entry.primitive_kind == RendererPrimitiveKind::rounded_rect &&
         recorded(extent, damage, rounded_draws, entry.command_index)) ||
        (entry.primitive_kind == RendererPrimitiveKind::box_shadow &&
         recorded(extent, damage, box_shadow_draws, entry.command_index)) ||
        (entry.primitive_kind == RendererPrimitiveKind::backdrop_blur &&
         std::ranges::any_of(backdrop_passes, [&](const auto& pass) {
           return pass.source_index == entry.command_index;
         })) ||
        (entry.primitive_kind == RendererPrimitiveKind::image &&
         std::ranges::find(submitted_image_indices, entry.command_index) != submitted_image_indices.end());
    if (submitted) {
      submit();
      append_resource(
          result.submitted_resources,
          result.submitted_draws,
          entry.primitive_kind,
          entry.command_index,
          physical.command_index);
    }
  }

  const std::array supported{
      RendererPrimitiveKind::solid_rect,
      RendererPrimitiveKind::text_selection,
      RendererPrimitiveKind::text_caret,
      RendererPrimitiveKind::rounded_rect,
      RendererPrimitiveKind::text,
      RendererPrimitiveKind::image,
      RendererPrimitiveKind::box_shadow,
      RendererPrimitiveKind::backdrop_blur,
      RendererPrimitiveKind::effect,
  };
  result.dropped_resources = classify_renderer_dropped_resources(
      result.planned_resources, result.submitted_resources, supported);
  return result;
}

} // namespace cgpui
