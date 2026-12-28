#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void observation() {
  // Only the probe retains retirement counters. No public registry, extra
  // link dependency or platform metric collection on the production path.
  for (const auto* path : {"scene_texture.hpp", "scene_pass.hpp", "renderer_frame.hpp"})
    check(std::string("include/cgpui/renderer/") + path, {}, {"SceneImageObserver", "ImageAudit"});
  check("src/renderer/scene_image_observer_internal.hpp",
        {"thread_localSceneImageObserver*", "native_texture(", "vulkan_memory("},
        {"windows.h", "cgpui/ui/", "std::vector", "tests/", "iostream"}, 50);
  const Tokens isolated{"SetPrivateDataInterface", "objc_setAssociatedObject", "QueryVideoMemoryInfo",
                        "GetProcessMemoryInfo", "tests/", "cgpui/ui/", "image_audit.hpp"};
  const std::string dx = "src/renderer/dx12/dx12_scene_";
  check(dx + "target.cpp", {"native_texture(", "SceneImage::depth", "SceneImage::color"}, isolated);
  check(dx + "atlas.cpp", {"native_texture(", "dx12_reserve_scene_atlases(", "!slot.published",
        "slot.source.reset(", "slot.width!=source->width", "slot.height!=source->height",
        "D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST"}, isolated, 165);
  check(dx + "frame.cpp", {"dx12_reserve_scene_atlases("}, isolated);
  check("tests/renderer-dx12/mcpp.toml", {"dx12_scene_atlas_recovery_test.cpp"});
  check("tests/renderer-dx12/dx12_scene_atlas_recovery_test.cpp",
        {"dx12_submit_frame(", "dx12_native_glyph_command_api().close(", "dx12_attach_resource_sentinel(",
         "descriptor_write", "allocations_this_frame", "atlas(*state,blue,false)", "!centers(*state,2,1)"},
        {"state->failed=false"}, 165);
  const std::string vk = "src/renderer/vulkan/vulkan_scene_";
  check(vk + "targets.cpp", {"vulkan_scene_image_allocated(", "vulkan_release_scene_image(",
        "vulkan_destroy_image_texture_resource(", "vulkan_memory("}, isolated);
  check(vk + "atlas.cpp", {"vulkan_scene_image_allocated(", "vulkan_release_scene_image("}, isolated);
  for (const auto* suffix : {"record.mm", "atlas.mm"})
    check(std::string("src/renderer/metal/metal_scene_") + suffix, {"native_texture("}, isolated);
}

void pressure() {
  const std::string base = "tests/scene3d/";
  check(base + "mcpp.toml", {"[targets.lab_scene3d_pressure]", "[targets.lab_scene3d_cycles]", "image_audit_test.cpp",
        "image_marker_win32.cpp", "image_marker_macos.mm", "process_sample.cpp", "video_memory.cpp"});
  check(base + "pressure.cpp", {"audit.matches(", "audit.sample(", "print_process_sample(", "print_video_memory(",
        "device_generation", "set_after_frame_callback("}, {"request_capture(", "request_pixel_capture("}, 140);
  check(base + "pressure_view.hpp", {"with_camera(", "draw_scene(", "texture_uploads("},
        {"request_capture(", "upload_image(", "renderer/dx12/"}, 120);
  check(base + "cycles.cpp", {"cycles=100", "create_renderer(", "nested.glb", "nested.gltf",
        "begin_target_frame(renderer,false)", "audit.matches(", "retired.expired()", "texture.expired()",
        "WindowWakeupRequested", "request_wakeup_after(3000)"}, {"request_pixel_capture(", "sleep_for("}, 155);
  check(base + "image_audit.cpp", {"ImageAudit::vulkan_memory(", "retired_", "created_"}, {}, 120);
  check(base + "image_marker_win32.cpp", {"SetPrivateDataInterface(", "Release("}, {}, 85);
  check(base + "image_marker_macos.mm", {"objc_setAssociatedObject(", "dealloc"}, {}, 65);
  check(base + "probe_loop.hpp", {"native_probe_loop.hpp", "native_probe::configure_probe_loop"});
  check(base + "probe_loop_macos.mm", {"schedule_timer(16", "next_probe_frame("}, {"NSApp"}, 20);
  check("tests/support/native_probe_loop_macos.mm", {"schedule_timer(", "[NSAppstop:nil]", "postEvent:",
        "NSApplicationWillTerminateNotification", "std::_Exit(EXIT_FAILURE)"},
        {"[NSAppterminate:"}, 65);
  check(base + "process_sample.cpp", {"GetProcessHandleCount(", "K32GetProcessMemoryInfo(", "/proc/self/status",
        "/proc/self/fd", "task_info("}, {}, 110);
  check(base + "video_memory.cpp", {"EnumAdapterByLuid(", "QueryVideoMemoryInfo("}, {"EnumAdapters("}, 85);
  check(base + "mcpp.toml", {"heap_probe.cpp", "heap_probe_test.cpp", "native_probe_loop.cpp", "native_probe_loop_macos.mm"});
  check(base + "mcpp.toml", {"[targets.lab_scene3d_children]", "child_frames.cpp"});
  check(base + "child_frames.cpp", {"try_open_window(", "WindowKind::normal", "cx.request_render()",
        "schedule_timer(2", "interleaved<2", "!scene.expired()", "!atlas.expired()", "audit.sample(",
        "software_adapter&&!allow_software"}, {"request_pixel_capture(", "request_capture(", "sleep_for("}, 190);
  check(base + "cycles.cpp", {"--heap-probe", "heap->idle_trim(std::cerr,cycle)"}, {"malloc_trim(", "mallinfo2("});
  check(base + "heap_probe.hpp", {"classHeapProbe", "parse_smaps_rollup("}, {"malloc.h", "{return"}, 35);
  check(base + "heap_probe.cpp", {"mallinfo2()", "malloc_trim(0)", "/proc/self/smaps_rollup",
        "HeapProbe::closed(", "HeapProbe::idle_trim("}, {"cgpui/", "Renderer", "setenv("}, 140);
  check("scripts/dev/scene_heap.py", {"defsummarize(", "watermarks.summarize(", "before_trim",
        "after_trim", "trim_delta", "rss_comparison"}, {"subprocess"}, 100);
  check("tests/ci/scene_heap_fixture_test.py", {"assertRaises(", "summarize("}, {}, 135);
  check(base + "model_churn.hpp", {"audit.matches(", "print_process_sample("});
  check("scripts/dev/scene_watermarks.py", {"defsummarize(", "scene3d.images", "checkpoints("}, {}, 185);
  check("tests/ci/scene_watermarks_fixture_test.py", {"assertRaises(", "summarize("}, {}, 165);
  check("scripts/ci/check_scene_consumers.py", {"definventory(", "check_scene_shader_payloads",
        "scene-gltf", "scene-pass", "scene3d"}, {"subprocess", "os.system("}, 145);
  check("tests/ci/scene_consumers_fixture_test.py", {"scene.inventory(", "scene.main(", "assertRaises("}, {}, 120);
}
} // namespace

int main() try {
  observation();
  pressure();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
