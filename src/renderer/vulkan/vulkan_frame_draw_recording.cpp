#include "vulkan_frame_draw_recording_internal.hpp"

#include "vulkan_frame_pipeline_switch_internal.hpp"

namespace cgpui {

void vulkan_record_frame_draws(
    VkCommandBuffer command_buffer,
    VkExtent2D extent,
    const VulkanRoundedRectPipelineResources& rounded_rect_pipeline_resources,
    const VulkanRoundedRectBufferResources& solid_rect_buffers,
    const VulkanRoundedRectBufferResources& rounded_rect_buffers,
    const VulkanTextPipelineResources& text_pipeline_resources,
    const VulkanTextVertexBufferResources& text_vertex_buffer,
    std::span<const VulkanTextDrawCommand> text_commands,
    const VulkanImagePipelineResources& image_pipeline_resources,
    const VulkanImageVertexBufferResources& image_vertex_buffer,
    std::span<const VulkanImageDrawCommand> image_commands,
    std::span<const VulkanFrameDrawOrderEntry> draw_order,
    const VulkanBoxShadowDrawResources& box_shadow,
    const VulkanCustomEffects* custom,
    VkRect2D damage) {
  static const VulkanRoundedRectBufferResources no_box_shadows;
  const VulkanRoundedRectBufferResources& box_shadow_buffers =
      box_shadow.buffers != nullptr ? *box_shadow.buffers : no_box_shadows;
  VulkanFrameDrawOrderCursor cursor(
      draw_order,
      solid_rect_buffers.draws,
      rounded_rect_buffers.draws,
      text_commands,
      image_commands,
      box_shadow.pipeline != nullptr ? box_shadow_buffers.draws
                                     : std::span<const VulkanRoundedRectDrawRange>{});
  VulkanFramePipelineSwitchState switch_state;
  while (const std::optional<VulkanResolvedFrameDraw> resolved = cursor.next()) {
    if (resolved->resource_kind == VulkanFrameDrawResourceKind::effect) {
      if (custom) custom->record(command_buffer, extent, resolved->resource_index);
      switch_state = {}; // Each effect is a batch boundary, even for adjacent effects.
      continue;
    }
    const auto record_geometry = [&](const VulkanRoundedRectPipelineResources& pipeline,
                                     const VulkanRoundedRectBufferResources& buffers) {
      const auto& draw = buffers.draws[resolved->resource_index];
      const auto scissor = vulkan_rounded_rect_draw_scissor(extent, draw, damage);
      // Planning mutates the active bindings. A skipped partial draw must
      // leave them describing the last command actually sent to Vulkan.
      if (damage.extent.width && !scissor.extent.width) return;
      const auto switch_plan =
          vulkan_plan_frame_pipeline_switch(switch_state, resolved->resource_kind);
      if (switch_plan.bind_geometry) {
        vulkan_bind_rounded_rect_draw_state(
            command_buffer, extent, pipeline, buffers, switch_plan.bind_pipeline);
      }
      vulkan_record_rounded_rect_draw(command_buffer, draw, scissor);
    };
    if (resolved->resource_kind == VulkanFrameDrawResourceKind::solid_rect) {
      record_geometry(rounded_rect_pipeline_resources, solid_rect_buffers);
      continue;
    }
    if (resolved->resource_kind == VulkanFrameDrawResourceKind::rounded_rect) {
      record_geometry(rounded_rect_pipeline_resources, rounded_rect_buffers);
      continue;
    }
    if (resolved->resource_kind == VulkanFrameDrawResourceKind::box_shadow) {
      record_geometry(*box_shadow.pipeline, box_shadow_buffers);
      continue;
    }
    const auto switch_plan =
        vulkan_plan_frame_pipeline_switch(switch_state, resolved->resource_kind);
    if (resolved->resource_kind == VulkanFrameDrawResourceKind::text) {
      if (switch_plan.bind_geometry) {
        vulkan_bind_text_draw_state(
            command_buffer,
            extent,
            text_pipeline_resources,
            text_vertex_buffer,
            switch_plan.bind_pipeline);
      }
      vulkan_record_text_draw(
          command_buffer,
          extent,
          text_pipeline_resources,
          text_commands[resolved->resource_index]);
    } else if (resolved->resource_kind == VulkanFrameDrawResourceKind::image) {
      if (switch_plan.bind_geometry) {
        vulkan_bind_image_draw_state(
            command_buffer,
            extent,
            image_pipeline_resources,
            image_vertex_buffer,
            switch_plan.bind_pipeline);
      }
      vulkan_record_image_draw(
          command_buffer,
          extent,
          image_pipeline_resources,
          image_commands[resolved->resource_index]);
    }
  }
}

} // namespace cgpui
