#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const std::string vk = "src/renderer/vulkan/vulkan_";
const std::string dx = "src/renderer/dx12/dx12_";
const Tokens no_wait{"vkWaitSemaphores", "vkWaitForFences(", "vkDeviceWaitIdle(", "vkQueueWaitIdle(",
                     "WaitForSingleObject", "SetEventOnCompletion(", "->Wait(", "std::this_thread"};

void contract() {
  const std::string clean = "renderer_dx12_producer_header_cleanliness.cpp";
  check("include/cgpui/renderer/dx12_producer.hpp", {"structID3D12CommandQueue;", "dx12_producer_queue(",
        "constDx12ImageRequest&"}, {"internal.hpp", "windows.h", "d3d12.h", "ID3D12Device", "{return"}, 25);
  check("tests/header_cleanliness/" + clean, {"#include\"cgpui/renderer/dx12_producer.hpp\""}, {}, 5);
  check("tests/header_cleanliness/mcpp.toml", {clean});
  check("scripts/ci/architecture-header-targets.txt", {"|tests/header_cleanliness/" + clean});
  leaf("renderer_vulkan_producer", "cgpui/renderer/vulkan_producer.hpp",
       {"create_vulkan_renderer_with_producer(", "RenderSurfaceDescriptor&"});
  for (const auto* file : {"renderer.hpp", "renderer_frame.hpp", "native_pass.hpp", "external_image.hpp"})
    check(std::string("include/cgpui/renderer/") + file, {}, {"dx12_producer", "vulkan_producer",
          "ID3D12CommandQueue", "ID3D12Fence", "VkSemaphore"});
  check("include/cgpui/renderer/external_vulkan.hpp", {"producer_family=UINT32_MAX", "timeline=0,value=0"});
  check("include/cgpui/renderer/external_dx12.hpp", {"ID3D12Fence*fence=nullptr", "value=0",
        "Dx12Producer*producer=nullptr"}, {"ID3D12CommandQueue"});
  check("src/renderer/external_submission.cpp", {"image.value!=UINT64_MAX",
      "request.producer_family==UINT32_MAX", "image.completed.use_count()"}, no_wait);
  check(dx + "external_image.cpp", {"image.fence->GetDevice(", "image.fence->GetCompletedValue()",
      "reached==UINT64_MAX", "reached<image.value"}, no_wait);
  check(dx + "native_pass_frame.cpp", {"dx12_check_frame_removal(state)"});
  check(dx + "frame_recovery.cpp", {"dx12_recover_removed_device(state)"});
}

void queue() {
  check(dx + "producer_internal.hpp", {"Dx12Ptr<ID3D12CommandQueue>&slot"}, {"Dx12State&"}, 20);
  check(dx + "producer.cpp", {"request.device!=producer->device", "D3D12_COMMAND_LIST_TYPE_DIRECT",
        "if(!queue)", "CreateCommandQueue(", "queue.Attach(candidate)"},
        {"state.queue", "ExecuteCommandLists(", "->Wait(", "->Signal(", "WaitForSingleObject"}, 35);
  check(dx + "external_image.cpp", {"state.texture_renderer->producer_queue", ".producer=&producer"},
        {"CreateCommandQueue("});
  check(dx + "texture_reset.cpp", {"renderer.producer_queue.Reset()"});
  check(vk + "producer.cpp", {"vulkan_window_renderer(descriptor,true)", "vkGetPhysicalDeviceFeatures2",
      "vkGetSemaphoreCounterValueKHR", "VulkanProducer::bind("}, no_wait, 55);
  check(vk + "renderer.cpp", {"vulkan_window_renderer(descriptor,false)"}, {"vkGetSemaphoreCounterValueKHR"});
  check(vk + "physical_device.cpp", {"vulkan_timeline_available(", "native_.producer.requested?2u:1u"});
  check(vk + "device.cpp", {"VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME", "producer?2u:1u",
      "native_.producer.bind(", ".pNext=producer?&timeline:nullptr"});
  check(vk + "external_image.cpp", {"producer.counter(", "reached<image.value"}, no_wait);
  check(vk + "image_texture_frame.cpp", {"failure==VK_ERROR_DEVICE_LOST", "recover_after_device_loss(failure,"});
  check(vk + "producer_waits_internal.hpp", {"1+detail::max_frame_native_passes"}, {"std::vector"}, 30);
  check(vk + "producer_waits.cpp", {"VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT", "values[0]=0",
      "std::max(values[slot],image.value)", "submission.pNext=&points"}, no_wait, 55);
  check(vk + "frame_submission.cpp", {"VulkanProducerWaits", "waits.attach(submit_info)"}, no_wait);
  check(vk + "surface_idle.cpp", {"!native_.producer.requested", "vkQueueWaitIdle(graphics_queue_)",
      "vkQueueWaitIdle(present_queue_)", "LossSite::operation"}, {}, 25);
  for (const auto* file : {"resize.cpp", "presentation_recovery.cpp"})
    check(vk + file, {"wait_for_surface_idle()", "idle.site"}, {"vkDeviceWaitIdle("});
  check(vk + "device_resources.cpp", {"vulkan_retirement_error(device_,vkDeviceWaitIdle)"});
  check(vk + "resize.cpp", {"repair_sync=presentation_blocked_", "repair_sync||image_available_"});
}

void tests() {
  const std::string dir = "tests/external_image/";
  check(dir + "mcpp.toml", {"queue_contract_test.cpp", "queue_waits_test.cpp", "queue_cycle.cpp",
      "queue_dx12.cpp", "queue_dx12_recovery.cpp", "queue_vulkan.cpp", "queue_vulkan_hooks.cpp",
      "queue_vulkan_resources.cpp", "queue_probe.cpp"});
  check(dir + "probe_frame.cpp", {"begin_probe_frame(", ".describe_timeout=true"}, {"renderer.begin_frame("});
  check(dir + "queue_channel.cpp", {"watchdog.join()", "++channel.source.counts->polls",
      "packet->writer=prepare(", "writer->pending()"}, {"vkQueueSubmit(", "ID3D12"}, 90);
  check(dir + "queue_cycle.cpp", {"writer->pending()", "scene.renderer.resize(",
      "gate.expired()", "channel->lease.expired()"}, {"vkQueueSubmit(", "ID3D12"}, 135);
  check(dir + "queue_dx12.cpp", {"select_queue(", "queue_->Wait(", "queue_->Signal("},
      {"CreateCommandQueue(", "done_->Signal("}, 115);
  check(dir + "mcpp.toml", {"queue_dx12_selection.cpp"});
  check(dir + "queue_dx12_selection.cpp", {"CreateCommandQueue(", "dx12_producer_queue(request)",
        "GetPrivateData(", "SetPrivateData(", "previous!=ordinal-1"}, no_wait, 45);
  check(dir + "queue_vulkan.cpp", {".pSignalSemaphores=&timeline", ".pWaitSemaphores=&gate",
      "observed<value", "observed==value"}, {}, 115);
  check(dir + "queue_vulkan_resources.cpp", {"request.producer_family,1,&queue"}, {}, 100);
  check(dir + "queue_vulkan_hooks.cpp", {"VK_TIMEOUT", "vkDeviceWaitIdle(", "VK_ERROR_DEVICE_LOST"},
      {"VulkanRendererState"}, 105);
  check(dir + "queue_dx12_recovery.cpp", {"dx12_remove_native_device(", "frame_retry_required",
        "dx12_producer_queue(", "DXGI_ERROR_NOT_FOUND"}, {}, 120);
  check("scripts/dev/check_external_image_probe.py", {"'--queue'", "queue_events(", "run_dx12("});
  check("scripts/dev/external_dx12_probe.py", {"verify(log.splitlines()", "timeout=60", "dx12_queue_events("},
      {"allow_software", "require_validation("}, 50);
  check("scripts/dev/external_image_events.py", {"publication_events(", "defverify("}, {}, 45);
  check("scripts/dev/external_queue_events.py", {"watchdog=0", "simulated_counter_loss=1"}, {}, 45);
}
} // namespace

int main() try {
  contract();
  queue();
  tests();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
