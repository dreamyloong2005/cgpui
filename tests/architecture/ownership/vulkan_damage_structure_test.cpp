#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "damage_rect_internal.hpp", {"vulkan_intersect_damage(", "vulkan_cover_damage("},
        {"vkCmd", "VulkanRendererState"}, 20);
  check(vk + "damage_rect.cpp", {"std::int64_t", "vulkan_intersect_damage("}, {"vkCmd"}, 50);
  check(vk + "damage_frame_internal.hpp", {"classVulkanDamageFrame", "remaining_bytes_", "std::span<conststd::byte>"},
        {"vulkan_internal.hpp", "VulkanRendererState"}, 65);
  check(vk + "damage_frame.cpp", {"geometry.vertices", "geometry.indices", "item.first_vertex",
        "vulkan_resolve_clip_stack_scissor(", "vulkan_intersect_damage(", "std::as_bytes(", "complete()"},
        {"VulkanRendererState", "vkMapMemory", "vkCmd", "std::hash"}, 145);
  check(vk + "damage_history_internal.hpp", {"classVulkanDamageHistory", "std::unique_ptr<VulkanDamageFrame>",
        "presented()noexcept"}, {"vulkan_internal.hpp", "VulkanRendererState"}, 45);
  check(vk + "damage_history.cpp", {"std::move(images_[image_index])", "pending_->difference(*previous)",
        "std::ranges::equal(a.vertices,b.vertices)", "std::ranges::equal(a.indices,b.indices)",
        "vulkan_cover_damage(region,before[i].bounds)", "vulkan_cover_damage(region,after[i].bounds)",
        "images_[*acquired_]=std::move(pending_)"}, {"vkCmd", "VulkanRendererState", "std::hash"}, 120);
  check(vk + "rounded_rect_buffers.cpp", {"damage->capture(kind,geometry)"});
  check(vk + "box_shadow_buffers.cpp", {"damage->capture(geometry)"});
  check(vk + "backdrop_blur_targets.cpp", {"require_vk_success(vkBindImageMemory(",
        "vkCreateImageView("}, {"VulkanDamageHistory", "VulkanRendererState"}, 185);
  check(vk + "swapchain_create_info.cpp", {"CGPUI_VULKAN_PARTIAL_REDRAW", ".clipped=partial_redraw?VK_FALSE:VK_TRUE"});
  check(vk + "swapchain_create.cpp", {"create_swapchain_targets(resources,create_info.clipped==VK_FALSE)"});
  check(vk + "composition_resources.cpp", {"create_swapchain_targets(resources)"}, {"damage_pass", "partial_redraw"});
  check(vk + "swapchain_render_pass.cpp", {".loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR",
        ".initialLayout=VK_IMAGE_LAYOUT_UNDEFINED", "if(!result||!partial_redraw)returnresult;",
        "color_attachment.initialLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR", "resources.damage_pass"});
  check(vk + "swapchain_install.cpp", {"damage_history_.reset(resources.images.size())"});
  check(vk + "swapchain_lifecycle.cpp", {"resources.damage_pass,resources.render_pass", "damage_history_={}",
        "damage_pass_=resources.damage_pass", "resources.damage_pass=VK_NULL_HANDLE"});
  check(vk + "presentation_recovery.cpp", {"damage_history_.invalidate()"});
  check(vk + "presentation.cpp", {"damage_history_.begin(swapchain_extent_,color,solids.order)",
        "damage_history_.acquire(image_index,recreate_after_frame)", "damage.extent.width?damage_pass_:render_pass_",
        ".damage=damage", "if(present_result==VK_SUCCESS&&!recreate_after_frame)damage_history_.presented()"},
        {"std::getenv", "vulkan_intersect_damage(", "vkCmd"}, 180);
  check(vk + "frame_diagnostic_resources.cpp", {"vulkan_intersect_damage(clip.scissor,damage)"});
  check("tests/renderer/mcpp.toml", {"vulkan_damage_history_test.cpp", "vulkan_damage_geometry_test.cpp",
        "vulkan_damage_pixel_test.cpp", "vulkan_damage_trace_test_support.cpp", "vulkan_damage_replay_test_support.cpp",
        "vulkan_damage_mixed_test.cpp", "vulkan_damage_passes_test_support.cpp", "vulkan_damage_passes_test.cpp",
        "vulkan_damage_changes_test_support.cpp", "vulkan_damage_changes_test.cpp",
        "vulkan_damage_sequence_test_support.cpp", "vulkan_damage_sequence_test.cpp",
        "vulkan_damage_layers_test_support.cpp", "vulkan_damage_backdrop_test_support.cpp",
        "vulkan_damage_backdrop_test.cpp", "vulkan_backdrop_bind_failure_test.cpp",
        "[targets.lab_vulkan_damage_effect]", "main=\"vulkan_damage_effect_probe.cpp\""});
  const std::string damage = "tests/renderer/vulkan_damage_";
  check(damage + "mixed_test.cpp", {"verify_damage_layers(", "text_ink_shape(", "draw_text(", "draw_image("},
        {"VulkanRendererState", "DamageTrace", "capture_pixels("}, 55);
  check(damage + "layers_test_support.hpp", {"structDamageLayers", "verify_damage_layers("},
        {"windows.h", "VkCommandBuffer", "replay("}, 30);
  check(damage + "sequence_test_support.hpp", {"classDamageSequence", "observe(", "position_"},
        {"VkCommandBuffer", "Renderer", "VulkanDamageHistory", "windows.h"}, 25);
  check(damage + "sequence_test_support.cpp", {"DamageSequence::observe(", "partial!=expected",
        "measured&&partial?seed_", "warm_", "layer_==layer"}, {"VkCommandBuffer", "Renderer"}, 35);
  check(damage + "sequence_test.cpp", {"first_measured", "layer==other", "a.observe(", "b.observe("},
        {"create_vulkan_renderer"}, 60);
  check(damage + "layers_test_support.cpp", {"slots[pass.image]", "slot.sequence.observe(", "completed.at(*recovered)",
        "recovery_same_pixels(", "draw_text_selection(", "draw_text_caret(", "changes_inside(pass.area,",
        "reference.at(slot.previous)", "trace.completed_pass(std::span(regions).first(blurs))",
        "offscreen_pass_count", "offscreen_targets_allocated", "replay(oracle,false", "replay(oracle,true"},
        {"VulkanRendererState", "VulkanDamageHistory", "capture_pixels("}, 160);
  check(damage + "trace_test_support.cpp", {"vkCmdBeginRenderPass", "info->renderArea", "frame.buffer==buffer",
        "frame.passes.matches(", "vkAcquireNextImageKHR", "vkQueueSubmit", "vkQueuePresentKHR"},
        {"VulkanRendererState"}, 135);
  check(damage + "passes_test_support.cpp", {"DamagePasses::matches(", "passes_[0].target",
        "4*backdrops+2", "same(size,extent)", "same(size,blur_sizes[i/4])"}, {"VulkanRendererState", "vkCmd"}, 55);
  check(damage + "passes_test.cpp", {"sequence(6)", "sequence(10)", "partial", "wrong_first", "wrong_second"},
        {"create_vulkan_renderer"}, 65);
  check(damage + "changes_test_support.cpp", {"changes_inside(", "before.encoding!=after.encoding",
        "before.rgba8[i]==after.rgba8[i]", "x>=right", "y>=bottom", "returnchanged;"},
        {"VulkanRendererState", "vkCmd", "create_vulkan_renderer"}, 35);
  check(damage + "changes_test.cpp", {"changes_inside(", "current.rgba8[i]", "UINT32_MAX", "pop_back()"},
        {"create_vulkan_renderer"}, 55);
  check(damage + "backdrop_test_support.cpp", {"draw_backdrop_blur(", "frame.draw_effect(", "pixel_near(",
        "submitted_draws.effect_count", "verify_damage_layers(", "VULKAN_DAMAGE_EFFECT",
        "encoded_channel(.5f,pixels.encoding)", "more_green", "more_blue"},
        {"VulkanRendererState", "effect_fixture", "vkCmd", "std::ifstream"}, 95);
  check(damage + "backdrop_test.cpp", {"verify_damage_backdrops()"}, {"EffectProgram", "getenv("}, 10);
  check(damage + "effect_probe.cpp", {"defined(_WIN32)", "EffectProgram::max_package_bytes",
        "EffectProgram::load(", "verify_damage_backdrops(*program)"}, {"effect_fixture", "slangc"}, 45);
  check("tests/renderer/vulkan_backdrop_bind_failure_test.cpp", {"cgpui::vkBindImageMemory",
        "vulkan_prepare_backdrop_blur_resources(", "vulkan_destroy_backdrop_blur_resources(",
        "trace.view_attempts", "trace.passes.released(3)", "VK_ERROR_OUT_OF_DEVICE_MEMORY"},
        {"ensure_vulkan_windows_loader", "create_vulkan_renderer"}, 150);
  check("tests/renderer/vulkan_damage_replay_test_support.cpp", {"pixels.rgba8!=expected.rgba8",
        "previous.find(pass.image)", "changes_inside(", "updated<total", "wait_for_test_frame(renderer)",
        "old->rgba8!=retained.rgba8", "regional"}, {"VulkanRendererState"}, 140);
  check("tests/renderer/vulkan_damage_pixel_test.cpp", {"replay(false,reference,adapter)",
        "replay(true,reference,adapter)", "renderer.resize(", "recovery_native_cycle(",
        "observations.uncaptured(", "trace.completed_pass()"}, {"VulkanRendererState", "capture_pixels("}, 110);
  check("include/cgpui/renderer/renderer_frame.hpp", {"RenderFrame"}, {"VulkanDamage", "VkRect2D"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
