#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const Tokens isolated{"cgpui/ui/", "generated/", "tests/", "examples/", "upload_image(",
    "request_pixel_capture(", "ExecuteCommandLists(", "vkQueueSubmit(", "vkQueuePresentKHR("};

void api() {
  leaf("renderer_native_pass", "cgpui/renderer/native_pass.hpp",
       {"structNativePassDescriptor", "enumclassNativeSync", "classNativePass", "expired()const;"});
  check("mcpp.toml", {"\"packages/native-pass\"", "\"tests/native_pass\""});
  check("packages/native-pass/mcpp.toml", {"cgpui.renderer=", "src/renderer/native/*.cpp"},
        {"cgpui.ui", "cgpui.renderer-", "cgpui.native-dx12", "cgpui.native-vulkan", "cgpui.native-metal"});
  for (const std::string package : {"renderer", "renderer-windows", "renderer-vulkan", "renderer-dx12",
                                     "renderer-metal", "ui", "render-graph", "compute", "mesh-pass", "scene-pass"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.native-", "src/renderer/native/"});
  for (const std::string name : {"vulkan", "dx12"}) {
    const auto header = "cgpui/renderer/native_" + name + ".hpp";
    const auto factory = "make_" + name + "_native_pass(";
    check("include/" + header, {"native_pass.hpp", factory, "void*)noexcept;"},
          {"internal.hpp", "windows.h", "vulkan.h", "d3d12.h", "Queue", "SwapChain", "{return"}, 40);
    const auto test = "renderer_native_" + name + "_header_cleanliness.cpp";
    check("tests/header_cleanliness/" + test, {header}, {}, 5);
    check("tests/header_cleanliness/mcpp.toml", {test});
    check("scripts/ci/architecture-header-targets.txt", {"|tests/header_cleanliness/" + test});
    const auto dir = "src/renderer/native_" + name + "/";
    check("mcpp.toml", {"\"packages/native-" + name + "\""});
    check("packages/native-" + name + "/mcpp.toml", {"cgpui.native-pass=", dir + "*.cpp"},
          {"cgpui.ui", "cgpui.renderer-", "cgpui.native-" + std::string(name == "dx12" ? "vulkan" : "dx12")});
    check(dir + "native_" + name + ".cpp", {factory, "NativeFactory::make("}, isolated, 25);
  }
  check("src/renderer/native/native_pass.cpp", {"NativeFactory::make(", "NativePass::expired()",
        "payload&&payload.use_count()==0", "ImageFormat::rgba8_unorm", "NativeSync::inline_graphics",
        "max_native_pixels"}, isolated, 75);
  check("src/renderer/native_state_internal.hpp", {"weak_ptr<detail::NativeDevice>", "std::mutex"}, isolated, 40);
  check("src/renderer/native_submission.cpp", {"NativeSubmission::bind(", "owner_before(", "std::ranges::sort(",
        "passes[i].use_count()==0", "NativeSubmission::record(", "std::get<Dx12NativeRecorder>",
        "std::get<VulkanNativeRecorder>"},
        {"NativeFactory", "native_pass.cpp", "vkQueue", "CommandQueue"}, 85);
}

void composition() {
  for (const auto* path : {"include/cgpui/renderer/renderer_commands.hpp", "include/cgpui/ui/paint.hpp"})
    check(path, {"shared_ptr<constNativePass>native_pass;"},
          {"native_dx12.hpp", "native_vulkan.hpp", "native_metal.hpp", "native_pass.hpp",
           "NativeSubmission", "NativeDevice"});
  check("src/ui/paint_native.cpp", {"PaintList::draw_native(", "pass.use_count()==0",
        "valid_offscreen_draw(", ".image.native_pass="},
        {"upload_image(", "NativeSubmission"}, 35);
  check("src/ui/render_view_commands.cpp", {".native_pass=image.native_pass"});
  check("src/renderer/renderer_image_validation.cpp", {"draw.native_pass&&(draw.scene||draw.filter||draw.mesh||draw.compute",
        "draw.native_pass.use_count()==0", "draw.native_pass->width", "draw.native_pass->height"});
  check("src/renderer/metal/metal_scene_frame.mm", {"draw.scene"}, {"draw.native_pass", "NativeSubmission::"});
  check("src/renderer/metal/metal_pass_plan.cpp", {"pass->backend!=RendererBackend::metal",
        "pass.use_count()==0", "ErrorCode::unsupported_platform", "max_native_pixels"});
  const std::string dx = "src/renderer/dx12/dx12_";
  check(dx + "native_pass_frame.cpp", {"resolve_clip_stack_scissor(", "max_frame_native_passes", "max_native_pixels",
        "state.owner_alive", "NativeSubmission::bind(", "dx12_record_native_pass("}, isolated, 125);
  check(dx + "native_pass_record.cpp", {"dx12_allocate_offscreen_texture(", "NativeImage::output",
        "OMSetRenderTargets(", "ClearRenderTargetView(", "NativeSubmission::record(", "ClearState(nullptr)",
        "D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE"}, isolated, 85);
  check(dx + "image_prepare.cpp", {"dx12_bind_native_passes("});
  check(dx + "textured_draw.cpp", {"dx12_native_pass_texture("});
  check(dx + "command_reuse_selection.cpp", {"image->native_pass"});
  check(dx + "renderer.cpp", {"native_device.reset()"});
  check(dx + "texture_reset.cpp", {"native_device.reset()", "native_passes.reset()"});
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "native_frame.cpp", {"max_native_pixels", "max_frame_native_passes", "NativeSubmission::bind(",
        "in_flight=std::move(target.scheduled)", "closed=true", "owner.reset()"}, isolated, 135);
  check(vk + "native_targets.cpp", {"NativeImageObserver", "VulkanImageProducer::color_attachment",
        "vkDestroyFramebuffer("}, isolated, 80);
  check(vk + "native_recording.cpp", {"vkCmdBeginRenderPass(", "NativeSubmission::record(", "vkCmdEndRenderPass("},
        isolated, 60);
  check(vk + "command_recording.cpp", {"effects.computes||effects.native", "effects.native->record("});
  check(vk + "image_texture_frame.cpp", {"native_.prepare(", "native_.commit("});
  check(vk + "image_draw_recording.cpp", {"offscreen.native->texture("});
  check(vk + "offscreen_pins.cpp", {"native.targets"}, {"in_flight.reset()"});
  check(vk + "device_resources.cpp", {"native_.close()", "native_.release("});
}

void probes() {
  const std::string base = "tests/native_pass/";
  check(base + "mcpp.toml", {"[targets.lab_native_probe]", "native_binding_test.cpp", "native_contract_test.cpp",
        "native_paint_test.cpp", "probe_recovery.cpp", "cgpui.native-vulkan=", "cgpui.native-dx12="},
        {"cgpui.scene-pass", "cgpui.render-graph", "cgpui.compute", "cgpui.mesh-pass"});
  check(base + "probe_callbacks.cpp", {"ClearRenderTargetView(", "vkCmdClearAttachments", "vkCmdSetScissor",
        "RSSetScissorRects("}, {"vkQueueSubmit(", "ExecuteCommandLists("}, 145);
  check(base + "native.cpp", {"close_with_pending_pass(", "old.pass->expired()", "pending.expired()"}, {}, 135);
  check(base + "probe_recovery.cpp", {"dx12_remove_native_device(", "VulkanLossSite::submit",
        "VulkanLossSite::acquire", "old.pass->expired()"}, {}, 130);
  check("scripts/dev/check_native_probe.py", {"require_validation(log)", "run('S6'"}, {}, 95);
  check("scripts/ci/check_offscreen_consumers.py", {"tests-native-pass/lab_native_probe", "'--native'",
        "'native-vulkan'", "'native-dx12'"}, {"subprocess"}, 100);
}
} // namespace

int main() try {
  api();
  composition();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
