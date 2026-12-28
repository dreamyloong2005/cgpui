#pragma once

#include "cgpui/renderer/glyph_atlas_production.hpp"
#include "cgpui/renderer/renderer_frame_diagnostic_snapshot.hpp"
#include "vulkan_backdrop_blur_plan_internal.hpp"
#include "vulkan_frame_draw_order_internal.hpp"
#include "vulkan_glyph_atlas_draw_bindings_internal.hpp"

#include <chrono>

namespace cgpui {

struct VulkanFrameDiagnosticResources {
  std::vector<RendererFrameResource> planned_resources;
  std::vector<RendererFrameResource> submitted_resources;
  RendererDrawCounts planned_draws;
  RendererDrawCounts submitted_draws;
  RendererDroppedResourceDiagnostics dropped_resources;
  std::size_t submitted_command_count = 0;
  std::size_t submitted_batch_count = 0;
};

[[nodiscard]] VulkanFrameDiagnosticResources
vulkan_build_frame_diagnostic_resources(
    VkExtent2D extent,
    std::span<const VulkanFrameDrawOrderEntry> draw_order,
    std::span<const VulkanRoundedRectDrawRange> solid_draws,
    std::span<const VulkanRoundedRectDrawRange> rounded_draws,
    std::span<const VulkanGlyphAtlasDrawBinding> text_bindings,
    std::span<const std::size_t> submitted_image_indices,
    std::span<const RendererCommandBatch> command_batches,
    std::span<const VulkanRoundedRectDrawRange> box_shadow_draws = {},
    std::span<const VulkanBackdropBlurPass> backdrop_passes = {},
    std::span<const VulkanRoundedRectDrawRange> effect_draws = {},
    std::span<const VulkanFrameDrawOrderEntry> resolved_order = {},
    VkRect2D damage = {});

[[nodiscard]] RendererFrameDiagnosticSnapshot
vulkan_build_frame_diagnostic_snapshot(
    std::size_t planned_command_count,
    std::size_t planned_batch_count,
    VulkanFrameDiagnosticResources resources,
    RendererUploadByteCounts upload_bytes,
    RendererFrameTimings timings);

[[nodiscard]] RendererUploadByteCounts vulkan_merge_upload_byte_counts(
    std::span<const GlyphAtlasProductionUploadCommand> glyph_uploads,
    RendererUploadByteCounts image_counts);

class VulkanFrameDiagnosticTimer {
 public:
  explicit VulkanFrameDiagnosticTimer(RendererFrameTimings initial = {});
  void finish_stage(RendererFrameTimingStage stage);
  [[nodiscard]] RendererFrameTimings timings() const;

 private:
  using Clock = std::chrono::steady_clock;
  Clock::time_point stage_start_;
  RendererFrameTimings timings_;
};

} // namespace cgpui
