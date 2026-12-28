#include "vulkan_custom_effects_internal.hpp"
#include "vulkan_state_internal.hpp"

#include "../planning/effect_geometry_internal.hpp"
#include "vulkan_indexed_pipeline_internal.hpp"
#include "vulkan_clip_scissor_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace cgpui {
namespace {
Result<void> require_spirv(const EffectHandle& program) {
  if (!program) return std::unexpected(Error{ErrorCode::invalid_argument, "Empty effect"});
  if (program->spirv_vertex().empty())
    return std::unexpected(Error{ErrorCode::unsupported_platform, "Rectangle effect has no SPIR-V target"});
  return {};
}

Result<VulkanRoundedRectPipelineResources> pipeline_for(VkDevice device, VkRenderPass pass,
    const EffectHandle& program, std::vector<VulkanEffectPipeline>& cache) {
  for (const auto& entry : cache)
    if (entry.program.lock() == program) return entry.resources;

  constexpr auto xy = VK_FORMAT_R32G32_SFLOAT;
  constexpr auto xyzw = VK_FORMAT_R32G32B32A32_SFLOAT;
  VkVertexInputAttributeDescription inputs[12]{
      {0, 0, xy, offsetof(EffectVertex, position)},
      {1, 0, xy, offsetof(EffectVertex, uv)},
      {2, 0, xyzw, offsetof(EffectVertex, info)},
      {3, 0, VK_FORMAT_R32_SFLOAT, offsetof(EffectVertex, opacity)}};
  for (std::uint32_t i = 0; i < 8; ++i)
    inputs[i + 4] = {i + 4, 0, xyzw, std::uint32_t(offsetof(EffectVertex, params)) + 16 * i};

  VulkanRoundedRectPipelineResources pipeline;
  if (auto result = vulkan_create_indexed_pipeline(device, pass,
          {program->spirv_vertex(), program->spirv_fragment(),
           {0, sizeof(EffectVertex), VK_VERTEX_INPUT_RATE_VERTEX}, inputs}, pipeline); !result)
    return std::unexpected(result.error());
  cache.push_back({program, pipeline});
  return pipeline;
}
} // namespace

Result<void> VulkanRendererState::prepare_effect(const EffectHandle& program) {
  if (auto live = require_live_device(); !live) return live;
  if (auto ok = require_spirv(program); !ok) return ok;
  if (presentation_blocked_ || !render_pass_)
    return std::unexpected(Error{ErrorCode::frame_not_ready, "Vulkan effect pass is not ready"});
  // No mutation of in-flight bindings. Expired entries retire after the fence.
  auto pipeline = pipeline_for(device_, render_pass_, program, custom_effects_.cache);
  if (!pipeline) return std::unexpected(pipeline.error());
  return {};
}

Result<void> VulkanCustomEffects::prepare(VkPhysicalDevice physical, VkDevice device,
    VkRenderPass pass, VkExtent2D extent, DpiScale scale, std::span<const EffectDraw> effects) {
  // Reject the complete request before clipping or preparing any of its pipelines.
  for (const auto& effect : effects)
    if (auto ok = require_spirv(effect.program); !ok) return ok;
  // The preceding frame's fence has completed. These commands are single use.
  bindings.clear();
  buffers.draws.clear();
  std::erase_if(cache, [device](auto& entry) {
    if (!entry.program.expired()) return false;
    vulkan_destroy_rounded_rect_pipeline_resources(device, entry.resources);
    return true;
  });
  if (effects.empty()) return {};
  if (effects.size() > std::numeric_limits<std::uint32_t>::max() / 6)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Too many effects"));
  std::vector<EffectVertex> vertices;
  std::vector<std::uint32_t> indices;
  bindings.resize(effects.size());
  for (std::size_t i = 0; i < effects.size(); ++i) {
    const auto& effect = effects[i];
    auto quad = build_effect_geometry(effect, scale);
    if (!quad) return std::unexpected(quad.error());
    if (quad->draws.empty()) continue;
    auto range = quad->draws.front();
    if (!vulkan_resolve_clip_stack_scissor(extent, range.clip_rect, {}).visible) continue;
    auto pipeline = pipeline_for(device, pass, effect.program, cache);
    if (!pipeline) return std::unexpected(pipeline.error());
    range.source_index = i;
    range.first_vertex = vertices.size();
    range.first_index = indices.size();
    for (auto index : quad->indices)
      indices.push_back(static_cast<std::uint32_t>(range.first_vertex) + index);
    vertices.insert(vertices.end(), quad->vertices.begin(), quad->vertices.end());
    buffers.draws.push_back(range);
    bindings[i] = {*pipeline, range};
  }
  if (vertices.empty()) return {};
  buffers.vertex_count = vertices.size();
  buffers.index_count = indices.size();
  buffers.vertex_byte_size = vertices.size() * sizeof(EffectVertex);
  buffers.index_byte_size = indices.size() * sizeof(std::uint32_t);
  if (auto r = vulkan_upload_frame_geometry_buffer(physical, device, vertices.data(),
          buffers.vertex_byte_size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, buffers.vertices); !r)
    return r;
  return vulkan_upload_frame_geometry_buffer(physical, device, indices.data(),
      buffers.index_byte_size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, buffers.indices);
}

void VulkanCustomEffects::record(VkCommandBuffer commands, VkExtent2D extent, std::size_t i) const {
  const auto& binding = bindings[i];
  if (!binding.pipeline.ready()) return;
  vulkan_bind_rounded_rect_draw_state(commands, extent, binding.pipeline, buffers);
  vulkan_record_rounded_rect_draw(commands, extent, binding.range);
}

void VulkanCustomEffects::release_pipelines(VkDevice device) {
  bindings.clear();
  for (auto& entry : cache)
    vulkan_destroy_rounded_rect_pipeline_resources(device, entry.resources);
  cache.clear();
}

} // namespace cgpui
