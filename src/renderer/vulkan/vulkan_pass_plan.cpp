#include "vulkan_pass_plan_internal.hpp"

#include "../renderer_image_validation_internal.hpp"
#include "vulkan_clip_scissor_internal.hpp"

namespace cgpui {

Result<void> VulkanPassPlan::collect(std::span<const ImageDraw> draws, VkExtent2D surface,
                                     const VkPhysicalDeviceLimits& limits) {
  for (const auto& draw : draws) {
    if (!draw.filter && !draw.compute && !draw.mesh && !draw.native_pass) continue;
    if (auto valid = renderer_validate_image_draw(draw); !valid) return std::unexpected(valid.error());
    if (!vulkan_resolve_clip_stack_scissor(surface, draw.clip_rect, draw.clip_stack).visible) continue;
    if (draw.native_pass) {
      if (auto ok = add(draw.native_pass, limits); !ok) return ok;
    } else if (draw.filter) {
      if (auto ok = add(draw.filter, limits); !ok) return ok;
    } else if (draw.compute) {
      if (auto ok = add(draw.compute, limits); !ok) return ok;
    } else if (!draw.mesh->sampled()) {
      if (auto ok = add(draw.mesh, limits); !ok) return ok;
    } else {
      // Every root is immutable. The first visit to any node also visits
      // its entire upstream chain. First occurrence gives a topological order.
      if (std::ranges::contains(meshes.visible(), draw.mesh)) continue;
      const auto chain = detail::mesh_chain(draw.mesh);
      if (chain.filter) {
        if (auto ok = add(chain.filter, limits); !ok) return ok;
      }
      if (chain.compute) {
        if (auto ok = add(chain.compute, limits); !ok) return ok;
      }
      for (const auto& mesh : chain.ordered())
        if (auto ok = add(mesh, limits); !ok) return ok;
    }
  }
  return {};
}

} // namespace cgpui
