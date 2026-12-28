#include "vulkan_command_recording_internal.hpp"
#include "vulkan_compute_frame_internal.hpp"
#include "vulkan_frame_draw_recording_internal.hpp"
#include "vulkan_filter_frame_internal.hpp"
#include "vulkan_image_submission_diagnostics_internal.hpp"
#include "vulkan_mesh_frame_internal.hpp"
#include "vulkan_native_frame_internal.hpp"
#include "vulkan_scene_frame_internal.hpp"

#include <algorithm>
#include <cstdint>

namespace cgpui {

Result<VulkanFrameCommandRecordingResult> record_vulkan_frame_command_buffer(
    const VulkanFrameRecordingInput& input,
    VulkanFrameCommandReuseState& command_reuse_state) {
  const auto& target = input.target;
  const auto& geometry = input.geometry;
  const auto& text = input.text;
  const auto& images = input.images;
  const auto& effects = input.effects;
  const bool extra_effects = effects.custom || effects.scenes || effects.filters ||
                             effects.meshes || effects.computes || effects.native;
  const bool partial = target.damage.extent.width != 0;
  if (partial) {
    const auto fits = [](std::int32_t start, std::uint32_t length, std::uint32_t limit) {
      const auto end = std::int64_t{start} + length;
      return start >= 0 && length != 0 && end <= limit && end <= INT32_MAX;
    };
    const auto [offset, size] = target.damage;
    if (!fits(offset.x, size.width, target.extent.width) ||
        !fits(offset.y, size.height, target.extent.height))
      return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
                                          "Vulkan damage exceeds the framebuffer"));
    const auto supported = [](VulkanFrameDrawOrderEntry entry) {
      const auto kind = entry.primitive_kind;
      return kind == RendererPrimitiveKind::solid_rect || kind == RendererPrimitiveKind::rounded_rect ||
             kind == RendererPrimitiveKind::box_shadow;
    };
    if (extra_effects || !effects.backdrop_blur.passes.empty() || !images.draws.empty() ||
        !text.glyph_atlas_draw_bindings.empty() || !text.glyph_atlas_draw_quads.empty() ||
        !std::ranges::all_of(input.draw_order, supported))
      return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
                                          "Vulkan partial redraw requires geometry only"));
  }
  const VulkanBoxShadowDrawResources& box_shadow = effects.box_shadow;
  if (auto result = vulkan_validate_glyph_atlas_draw_bindings(
          text.glyph_atlas_draw_bindings, text.glyph_atlas_draw_quads, text.glyph_atlas);
      !result) {
    return std::unexpected(result.error());
  }
  auto text_draw_commands = vulkan_plan_text_draw_commands(
      text.glyph_atlas_draw_bindings, text.pipeline, text.vertex_buffer);
  if (!text_draw_commands) {
    return std::unexpected(text_draw_commands.error());
  }
  auto image_draw_commands = vulkan_plan_image_draw_commands(
      images.draws, images.textures, images.pipeline, images.vertex_buffer, &images.uploads,
      {effects.scenes, effects.filters, effects.meshes, effects.computes, effects.native}, target.extent);
  if (!image_draw_commands) {
    return std::unexpected(image_draw_commands.error());
  }
  if (auto result = vulkan_validate_rounded_rect_draw_resources(
          geometry.pipeline, geometry.solid_rect_buffers);
      !result) {
    return std::unexpected(result.error());
  }
  if (auto result = vulkan_validate_rounded_rect_draw_resources(
          geometry.pipeline, geometry.rounded_rect_buffers);
      !result) {
    return std::unexpected(result.error());
  }
  const VulkanRoundedRectBufferResources no_box_shadows;
  const VulkanRoundedRectPipelineResources no_box_shadow_pipeline;
  const auto& box_shadow_buffers =
      box_shadow.buffers != nullptr ? *box_shadow.buffers : no_box_shadows;
  const auto& box_shadow_pipeline = box_shadow.pipeline != nullptr
                                        ? *box_shadow.pipeline
                                        : no_box_shadow_pipeline;
  if (auto result = vulkan_validate_rounded_rect_draw_resources(
          box_shadow_pipeline, box_shadow_buffers);
      !result) {
    return std::unexpected(result.error());
  }

  const bool has_pending_uploads =
      !text.uploads.uploads.empty() || !images.uploads.uploads.empty();
  const VulkanFrameCommandSignatureView signature{
      .render_pass = target.render_pass,
      .framebuffer = target.framebuffer,
      .extent = target.extent,
      .clear_color = target.clear_color,
      .rounded_rect_pipeline_layout = geometry.pipeline.layout,
      .rounded_rect_pipeline = geometry.pipeline.pipeline,
      .text_pipeline_layout = text.pipeline.layout,
      .text_pipeline = text.pipeline.pipeline,
      .image_pipeline_layout = images.pipeline.layout,
      .image_pipeline = images.pipeline.pipeline,
      .box_shadow_pipeline = box_shadow_pipeline.pipeline,
      .solid_vertex_buffer = geometry.solid_rect_buffers.vertices.buffer,
      .solid_index_buffer = geometry.solid_rect_buffers.indices.buffer,
      .rounded_vertex_buffer = geometry.rounded_rect_buffers.vertices.buffer,
      .rounded_index_buffer = geometry.rounded_rect_buffers.indices.buffer,
      .text_vertex_buffer = text.vertex_buffer.vertices.buffer,
      .image_vertex_buffer = images.vertex_buffer.vertices.buffer,
      .box_shadow_vertex_buffer = box_shadow_buffers.vertices.buffer,
      .box_shadow_index_buffer = box_shadow_buffers.indices.buffer,
      .solid_draws = geometry.solid_rect_buffers.draws,
      .rounded_draws = geometry.rounded_rect_buffers.draws,
      .text_commands = *text_draw_commands,
      .image_commands = *image_draw_commands,
      .box_shadow_draws = box_shadow_buffers.draws,
      .draw_order = input.draw_order,
  };
  // The signature excludes damage, capture and offscreen or custom passes.
  const bool single_use =
      partial || input.pixel_capture.enabled() || effects.backdrop_blur.active() || extra_effects;
  const VulkanFrameCommandReusePlan reuse_plan =
      vulkan_plan_frame_command_reuse(command_reuse_state, signature, has_pending_uploads, single_use);
  if (reuse_plan.action == VulkanFrameCommandReuseAction::reuse) {
    vulkan_commit_frame_command_reuse(command_reuse_state);
    return VulkanFrameCommandRecordingResult{
        .action = reuse_plan.action,
        .reason = reuse_plan.reason,
        .submitted_image_indices = vulkan_submitted_image_indices(
            target.extent, input.draw_order, *image_draw_commands),
    };
  }
  vulkan_invalidate_frame_command_reuse(command_reuse_state);

  if (auto result = require_vk_success(
          vkResetCommandBuffer(target.command_buffer, 0),
          "vkResetCommandBuffer failed");
      !result) {
    return std::unexpected(result.error());
  }

  const VkCommandBufferBeginInfo begin_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = 0,
  };
  if (auto result = require_vk_success(
          vkBeginCommandBuffer(target.command_buffer, &begin_info),
          "vkBeginCommandBuffer failed");
      !result) {
    return std::unexpected(result.error());
  }
  if (auto result = vulkan_record_glyph_atlas_uploads(
          target.command_buffer, text.glyph_atlas, text.uploads);
      !result) {
    return std::unexpected(result.error());
  }
  if (auto result = vulkan_record_image_texture_uploads(
          target.command_buffer, images.textures, images.uploads);
      !result) {
    return std::unexpected(result.error());
  }
  if (effects.scenes) effects.scenes->record(target.command_buffer);
  if (effects.filters) effects.filters->record(target.command_buffer);
  if (effects.computes) effects.computes->record(target.command_buffer);
  if (effects.meshes) effects.meshes->record(target.command_buffer);
  if (effects.native) effects.native->record(target.command_buffer);
  // Each UI segment starts with a fresh pipeline switch state and binds
  // its own viewport, scissor, graphics pipeline and draw resources.
  const auto record_draws =
      [&](std::span<const VulkanFrameDrawOrderEntry> segment) {
        vulkan_record_frame_draws(
            target.command_buffer, target.extent, geometry.pipeline,
            geometry.solid_rect_buffers, geometry.rounded_rect_buffers, text.pipeline,
            text.vertex_buffer, *text_draw_commands, images.pipeline,
            images.vertex_buffer, *image_draw_commands, segment, box_shadow, effects.custom, target.damage);
      };
  if (effects.backdrop_blur.active()) {
    (void)vulkan_record_backdrop_blur_frame(
        target.command_buffer, effects.backdrop_blur,
        {.render_pass = target.render_pass, .framebuffer = target.framebuffer,
         .extent = target.extent, .clear_color = target.clear_color},
        input.draw_order, record_draws);
  } else {
    VkClearValue clear_value{};
    clear_value.color = VkClearColorValue{{
        target.clear_color.r, target.clear_color.g,
        target.clear_color.b, target.clear_color.a}};
    const VkRenderPassBeginInfo render_pass_info{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = target.render_pass,
        .framebuffer = target.framebuffer,
        .renderArea = partial ? target.damage : VkRect2D{{0, 0}, target.extent},
        .clearValueCount = 1,
        .pClearValues = &clear_value,
    };
    vkCmdBeginRenderPass(
        target.command_buffer, &render_pass_info, VK_SUBPASS_CONTENTS_INLINE);
    record_draws(input.draw_order);
    vkCmdEndRenderPass(target.command_buffer);
  }
  vulkan_record_frame_pixel_capture(target.command_buffer, input.pixel_capture);
  if (auto result = require_vk_success(
          vkEndCommandBuffer(target.command_buffer),
          "vkEndCommandBuffer failed");
      !result) {
    return std::unexpected(result.error());
  }
  vulkan_commit_frame_command_recording(
      command_reuse_state, signature, has_pending_uploads,
      single_use);
  return VulkanFrameCommandRecordingResult{
      .action = VulkanFrameCommandReuseAction::record,
      .reason = reuse_plan.reason,
      .submitted_image_indices = vulkan_submitted_image_indices(
          target.extent, input.draw_order, *image_draw_commands),
  };
}

} // namespace cgpui
