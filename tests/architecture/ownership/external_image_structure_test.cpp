#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const Tokens isolated{"windows.h", "d3d12.h", "vulkan.h", "cgpui/ui/", "cgpui/dock/",
                      "cgpui/scene3d/", "tests/", "examples/", "generated/"};

void api() {
  leaf("renderer_external_image", "cgpui/renderer/external_image.hpp",
       {"ExternalImageDescriptor", "ExternalImageStatus", "ExternalImageCompletion", "atomic_bool"});
  check("include/cgpui/renderer/native_pass.hpp", {}, {"renderer/external_", "NativeRecorder", "ImageProvider"});
  for (const std::string name : {"vulkan", "dx12"}) {
    const auto factory = "make_" + name + "_external_image(";
    const auto header = "cgpui/renderer/external_" + name + ".hpp";
    check("include/" + header, {"external_image.hpp", factory, "ExternalImageCompletioncompleted;",
          "shared_ptr<void>lease;", "ImageProvider=", "void*)noexcept;"},
          {"internal.hpp", "windows.h", "d3d12.h", "vulkan.h", "Queue", "SwapChain", "{return"}, 45);
    const auto test = "renderer_external_" + name + "_header_cleanliness.cpp";
    check("tests/header_cleanliness/" + test, {header}, {}, 5);
    check("tests/header_cleanliness/mcpp.toml", {test});
    check("scripts/ci/architecture-header-targets.txt", {"|tests/header_cleanliness/" + test});
    const auto path = "src/renderer/external_" + name + "/";
    check("mcpp.toml", {"\"packages/external-" + name + "\""});
    check("packages/external-" + name + "/mcpp.toml", {"cgpui.native-pass=", path + "*.cpp"},
          {"cgpui.external-", "cgpui.ui", "cgpui.renderer-", "cgpui.scene"});
    check(path + "external_" + name + ".cpp", {factory, "NativeFactory::make("}, isolated, 20);
  }
  for (const std::string package : {"renderer", "renderer-windows", "renderer-vulkan", "renderer-dx12",
       "renderer-metal", "ui", "dock", "native-pass", "native-dx12", "native-vulkan", "native-metal", "scene-pass", "scene3d"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.external-", "src/renderer/external_"});
}

void lifetime() {
  check("src/renderer/external_cache.cpp", {"NativeDevice::prepare(", "NativeDevice::slot(",
        "NativeDevice::commit(", "NativeDevice::discard(", "entry.candidate.reset()"}, isolated, 65);
  check("src/renderer/external_submission.cpp", {"valid_payload(", "ExternalSubmission::acquire(",
        "image.device==request.device", "image.completed->load(std::memory_order_acquire)"},
        {"vkWait", "WaitFor", ".wait(", "vkQueue", "ExecuteCommandLists("}, 95);
  const std::string dx = "src/renderer/dx12/dx12_";
  check(dx + "external_image.cpp", {"GetDevice(", "GetDesc(", "DXGI_FORMAT_R8G8B8A8_UNORM",
        "CreateShaderResourceView(", "ExternalSubmission::waiting(", "device->discard()",
        "image.produce(", "commands.ClearState("}, {"ExecuteCommandLists(", "WaitFor", "dx12_wait_idle("}, 110);
  check(dx + "frame.cpp", {"Dx12ExternalCleanup"});
  check(dx + "presentation.cpp", {"device->commit()"});
  check(dx + "native_pass_frame.cpp", {"dx12_acquire_external_images(", "dx12_prepare_external_image(",
        "dx12_record_external_image("});
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "external_image.cpp", {"ExternalSubmission::validate(", "ExternalSubmission::waiting(",
        "vkCreateImageView(", "VulkanNativeTarget::discard_unsubmitted("},
        {"output.image=", "vkDestroyImage(", "vkQueueSubmit(", "vkDeviceWaitIdle("}, 70);
  check(vk + "native_frame.cpp", {"vulkan_acquire_external_images(", "owner->commit()", "owner->discard()"});
  check(vk + "native_recording.cpp", {"ExternalImageStatus::record", "image.produce("});
  check(vk + "offscreen_pins.cpp", {"target.discard_unsubmitted()", "native.discard_cache_update()"});
  check(vk + "retirement_internal.hpp", {"vulkan_retirement_error(", "PFN_vkDeviceWaitIdle"}, {}, 20);
  check(vk + "retirement.cpp", {"VK_ERROR_OUT_OF_HOST_MEMORY", "VK_ERROR_OUT_OF_DEVICE_MEMORY",
        "VK_ERROR_DEVICE_LOST"}, {"vkWaitForFences(", "while("}, 30);
}

void consumers() {
  const std::string base = "tests/external_image/";
  check("mcpp.toml", {"\"tests/external_image\""});
  check(base + "mcpp.toml", {"[targets.lab_external_image]", "cgpui.external-vulkan=", "cgpui.external-dx12=",
        "external_contract_test.cpp", "external_cache_test.cpp", "dock_scene_test.cpp", "recovery.cpp"},
        {"cgpui.scene", "cgpui.native-", "cgpui.compute", "cgpui.render-graph"});
  check(base + "dock_scene.cpp", {"session_.select(", "host_.layout(", "host_.paint(", "paint.draw_native("});
  check(base + "sequence.cpp", {"rejected_first_batch(", "memory_order_release", "source->close()"});
  check(base + "recovery.cpp", {"VulkanLossSite::submit", "VulkanLossSite::acquire", "dx12_remove_native_device("});
  check("scripts/dev/check_external_image_probe.py", {"require_validation(log)", "run(label,"}, {}, 100);
  check("scripts/ci/check_offscreen_consumers.py", {"tests-external-image/lab_external_image", "'--external'",
        "'external-vulkan'", "'external-dx12'"});
}
} // namespace

int main() try {
  api();
  lifetime();
  consumers();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
