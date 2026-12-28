#include "vulkan_scene_frame_internal.hpp"

#include "../renderer_image_validation_internal.hpp"
#include "vulkan_clip_scissor_internal.hpp"
#include "cgpui/renderer/scene_pass.hpp"

namespace cgpui {
namespace {
struct Request {
  ScenePass::Handle scene;
  VkExtent2D extent{};
  bool assigned = false;
};

bool fits(VkExtent2D extent, const VkPhysicalDeviceLimits& limits) {
  return extent.width <= limits.maxImageDimension2D && extent.height <= limits.maxImageDimension2D &&
         extent.width <= limits.maxFramebufferWidth && extent.height <= limits.maxFramebufferHeight &&
         extent.width <= limits.maxViewportDimensions[0] && extent.height <= limits.maxViewportDimensions[1];
}

Result<void> upload_geometry(VkPhysicalDevice physical, VkDevice device, VulkanSceneTarget& target) {
  const auto& scene = *target.scheduled;
  // A camera-only snapshot may still share the immutable vertex/index pair.
  const auto prior = target.committed.lock();
  if (prior && &prior->vertices == &scene.vertices && &prior->indices == &scene.indices) return {};
  target.committed.reset();
  if (auto ok = vulkan_upload_frame_geometry_buffer(physical, device, scene.vertices.data(),
          scene.vertices.size() * sizeof(SceneVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, target.vertices);
      !ok) return ok;
  return vulkan_upload_frame_geometry_buffer(physical, device, scene.indices.data(),
      scene.indices.size() * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, target.indices);
}
} // namespace

Result<void> VulkanSceneFrame::prepare(VkPhysicalDevice physical, VkDevice device,
    const VkPhysicalDeviceLimits& limits, VkExtent2D surface, std::span<const ImageDraw> draws) {
  std::array<Request, 8> slots{};
  std::size_t count = 0;
  std::uint64_t pixels = 0;
  for (const auto& draw : draws) {
    if (!draw.scene) continue;
    if (auto valid = renderer_validate_image_draw(draw); !valid) return std::unexpected(valid.error());
    const VkExtent2D extent{draw.asset.pixel_width, draw.asset.pixel_height};
    if (!fits(extent, limits) || draw.scene->atlas->width > limits.maxImageDimension2D ||
        draw.scene->atlas->height > limits.maxImageDimension2D)
      return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan scene exceeds device limits"));
    if (!vulkan_resolve_clip_stack_scissor(surface, draw.clip_rect, draw.clip_stack).visible) continue;
    if (std::ranges::any_of(std::span{slots}.first(count), [&](const Request& r) {
          return r.scene == draw.scene && r.extent.width == extent.width && r.extent.height == extent.height;
        })) continue;
    pixels += std::uint64_t(extent.width) * extent.height;
    if (count == slots.size() || pixels > 16ull * 1024 * 1024)
      return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan scene target budget exceeded"));
    slots[count++] = {draw.scene, extent};
  }
  if (!count) {
    if (pipeline) release(device);
    return {};
  }
  if (!pipeline) {
    if (auto ok = create_pass(physical, device, *slots.front().scene); !ok) {
      release(device);
      return ok;
    }
    targets.reserve(slots.size());
  }
  // An acquisition/recording failure may have left unsubmitted requests.
  for (auto& target : targets) {
    target.scheduled.reset();
    target.atlas.retire_staging(device);
  }
  auto requests = std::span{slots}.first(count);
  // Protect exact hits before reassigning any same-sized storage. Never use
  // the UI image id as a scene key, even for two draws in the same frame.
  enum class Match { snapshot, atlas, extent };
  for (auto match : {Match::snapshot, Match::atlas, Match::extent}) {
    for (auto& request : requests) {
      if (request.assigned) continue;
      for (auto& target : targets) {
        if (target.scheduled || !target.matches(request.extent)) continue;
        if (match == Match::snapshot && target.committed.lock() != request.scene) continue;
        if (match == Match::atlas && target.atlas.committed.lock() != request.scene->atlas) continue;
        target.scheduled = request.scene;
        target.render = match != Match::snapshot;
        request.assigned = true;
        break;
      }
    }
  }
  for (auto& target : targets)
    if (!target.scheduled) target.release(device);
  std::erase_if(targets, [](const auto& target) { return !target.scheduled; });
  for (const auto& request : requests) {
    if (request.assigned) continue;
    auto& target = targets.emplace_back();
    if (auto ok = create_target(physical, device, request.extent, target); !ok) {
      release(device);
      return ok;
    }
    target.scheduled = request.scene;
    target.render = true;
  }
  for (auto& target : targets) {
    if (!target.render) continue;
    if (auto ok = target.atlas.prepare(physical, device, descriptors, *target.scheduled); !ok) {
      release(device);
      return ok;
    }
    if (auto ok = upload_geometry(physical, device, target); !ok) {
      release(device);
      return ok;
    }
  }
  return {};
}
} // namespace cgpui
