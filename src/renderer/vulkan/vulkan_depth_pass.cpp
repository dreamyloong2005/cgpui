#include "vulkan_depth_pass_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

namespace cgpui {
namespace {
bool supports(VkPhysicalDevice physical, VkFormat format, VkFormatFeatureFlags required) {
  VkFormatProperties props{};
  vkGetPhysicalDeviceFormatProperties(physical, format, &props);
  return (props.optimalTilingFeatures & required) == required;
}
} // namespace

Result<void> VulkanDepthPass::create(VkPhysicalDevice physical, VkDevice device, VulkanDepthSource producer) {
  source = producer;
  constexpr auto rgba = VK_FORMAT_R8G8B8A8_UNORM;
  const auto feature = source == VulkanDepthSource::scene ? VK_FORMAT_FEATURE_TRANSFER_DST_BIT :
                                                         VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
  if (!supports(physical, rgba, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | feature |
      VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT))
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Vulkan depth pass requires a filterable RGBA8 color target with producer support"));
  for (auto format : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM}) {
    if (supports(physical, format, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
      depth_format = format;
      break;
    }
  }
  if (depth_format == VK_FORMAT_UNDEFINED)
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Vulkan depth pass requires a depth-only attachment"));

  const VkAttachmentDescription attachments[]{
      {.format = rgba, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
       .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
       .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
       .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
      {.format = depth_format, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
       .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
       .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
       .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL},
  };
  const VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
  const VkAttachmentReference depth{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
  const VkSubpassDescription subpass{.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1, .pColorAttachments = &color, .pDepthStencilAttachment = &depth};
  // Discard prior contents when rerendering. External visibility must be
  // global (not BY_REGION): UI sampling can resize or transform this texture.
  const VkSubpassDependency dependency{
      .srcSubpass = 0, .dstSubpass = VK_SUBPASS_EXTERNAL,
      .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
      .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT};
  const VkRenderPassCreateInfo info{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 2, .pAttachments = attachments, .subpassCount = 1, .pSubpasses = &subpass,
      .dependencyCount = 1, .pDependencies = &dependency};
  if (auto ok = require_vk_success(vkCreateRenderPass(device, &info, nullptr, &pass),
          "vkCreateRenderPass for offscreen depth pass failed"); !ok) return ok;
  // Same descriptor layout as the UI image pipeline, but a separate pool:
  // no uploaded image can be evicted or shadowed by a depth pass.
  return vulkan_create_image_texture_descriptor_resources(device, descriptors);
}

void VulkanDepthPass::release(VkDevice device) {
  vulkan_destroy_image_texture_descriptor_resources(device, descriptors);
  if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
  if (pass) vkDestroyRenderPass(device, pass, nullptr);
  layout = VK_NULL_HANDLE;
  pass = VK_NULL_HANDLE;
  depth_format = VK_FORMAT_UNDEFINED;
}
} // namespace cgpui
