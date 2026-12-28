#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "create_child_internal.hpp", {"Handlecandidate{}", "create(device,&info,nullptr,&candidate)",
      "if(status!=VK_SUCCESS)returnrequire_vk_success(", "destination=candidate;"},
      {"VulkanRendererState", "vkDestroy", "vkCreateGraphicsPipelines"}, 30);
  for (const auto* file : {"glyph_atlas_descriptors.cpp", "image_texture_descriptors.cpp"})
    check(vk + file, {"vulkan_create_child(device,vkCreateDescriptorSetLayout,",
        "vulkan_create_child(device,vkCreateDescriptorPool,"});
  for (const auto* kind : {"text", "image", "rounded_rect"})
    check(vk + kind + "_pipeline_resources.cpp", {"vulkan_create_child(device,vkCreatePipelineLayout,"});
  check(vk + "swapchain_render_pass.cpp", {"vulkan_create_child(device_,vkCreateRenderPass,"});
  check(vk + "sync.cpp", {"vulkan_create_child(device_,vkCreateCommandPool,"});
  check(vk + "sync.cpp", {"vulkan_create_child(device_,vkCreateSemaphore,semaphore_info,image_available_",
      "vulkan_create_child(device_,vkCreateFence,fence_info,in_flight_",
      "vulkan_create_child(device_,vkCreateSemaphore,semaphore_info,semaphore,"},
      {"nullptr,&image_available_)", "nullptr,&in_flight_)"});
  check("tests/renderer/vulkan_failed_create_test_support.hpp",
        {"fail_nth_create(", "invalid_destroy=true", "VK_ERROR_OUT_OF_HOST_MEMORY"}, {"VulkanRendererState"}, 55);
  check("tests/renderer/vulkan_device_recovery_create_outputs_test.cpp",
        {"fault.injected", "fault.invalid_destroy", "recovery_same_pixels(", "VulkanLossSite::resize_wait"},
        {"VulkanRendererState"}, 100);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
