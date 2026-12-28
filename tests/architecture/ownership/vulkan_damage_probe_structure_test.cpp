#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string vk = "tests/renderer/vulkan_damage_";
  const std::string dev = "scripts/dev/";
  check("tests/renderer/mcpp.toml", {"[targets.lab_vulkan_damage]", "main=\"vulkan_damage_probe.cpp\"",
        "vulkan_damage_queries_test_support.cpp", "vulkan_damage_memory_test_support.cpp",
        "vulkan_damage_measure_test_support.cpp", "vulkan_damage_output_test_support.cpp",
        "vulkan_damage_plain_test_support.cpp",
        "vulkan_damage_verify_test_support.cpp", "vulkan_damage_workload_test_support.cpp",
        "vulkan_damage_overlay_test_support.cpp", "vulkan_damage_overlay_test.cpp",
        "vulkan_damage_profile_commands_test_support.cpp", "vulkan_damage_profile_submission_test_support.cpp",
        "vulkan_damage_profiler_test_support.cpp"});
  check(vk + "probe.cpp", {"defined(_WIN32)", "DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2",
        "verify_damage_workload(mixed)", "measure_damage_workload(", "measure_plain_damage_workload(",
        "plain-partial", "plain-full"}, {"vkCmd", "vkQueue"}, 50);
  check(vk + "benchmark_test_support.hpp", {"damage_warmup=120", "damage_frames=1200", "classDamageProfiler"},
        {"VulkanRendererState", "vkCmd"}, 70);
  check(vk + "profile_internal.hpp", {"DamageSample*pending", "DamageQueriesqueries", "VkFencefence"},
        {"VulkanRendererState"}, 60);
  check(vk + "queries_test_support.cpp", {"vkGetDeviceProcAddr(", "timestampValidBits", "timestampPeriod",
        "VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT", "VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT",
        "VK_QUERY_RESULT_WITH_AVAILABILITY_BIT", "results[2]-results[0]"},
        {"VK_QUERY_RESULT_WAIT_BIT", "vkQueueWaitIdle", "vkDeviceWaitIdle"}, 115);
  check(vk + "memory_test_support.cpp", {"EnumAdapterByLuid(", "QueryVideoMemoryInfo(0,",
        "DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL", "process.PrivateUsage"}, {"EnumAdapters("}, 75);
  check(vk + "profiler_test_support.cpp", {"deviceNodeMask!=1", "VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU",
        "s.queries.destroy()", "s.retired=s.valid&&s.idle", "active->real.vkWaitForFences("},
        {"VulkanRendererState"}, 160);
  check(vk + "profile_commands_test_support.cpp", {"s.queries.begin(buffer)", "s.queries.end(buffer)",
        "vkCmdBeginRenderPass", "vkCmdCopyImageToBuffer", "vkCmdCopyBufferToImage", "map_bytes+=size",
        "vkCmdDrawIndexed=draw", "vkCmdDraw=draw_vertices", "if(active->current)active->valid=false"},
        {"vkWaitForFences", "VulkanRendererState"}, 110);
  check(vk + "profile_submission_test_support.cpp", {"s.real.vkWaitForFences(", "fences[0]!=s.fence",
        "s.pending->gpu_ns=*time", "elapsed.count()>=wrap", "entry->epoch!=s.epoch", "entry->image!=s.current->image"},
        {"vkDeviceWaitIdle", "vkQueueWaitIdle"}, 110);
  check(vk + "workload_test_support.cpp", {"index%damage_period", "draw_box_shadow(", "draw_rounded_rect(",
        "if(mixed)paint_damage_overlay(frame,index)"},
        {"request_pixel_capture", "present("}, 50);
  check(vk + "overlay_test_support.hpp", {"damage_overlay_visible(", "damage_overlay_ok(", "paint_damage_overlay("},
        {"vkCmd", "VulkanRendererState", "windows.h"}, 20);
  check(vk + "overlay_test_support.cpp", {"damage_period==60", "draw_text(", "draw_image(",
        "if(index==30)frame.upload_image(", "glyph_atlas_byte_count", "retained_image_byte_count",
        "pixel_near(", "ink.shaped()", "encoded_channel("},
        {"begin_pixel_capture", "request_pixel_capture", "present(", "vkCmd", "DamageProfiler"}, 105);
  check(vk + "overlay_test.cpp", {"Recorderfinal:RenderFrame", "paint_damage_overlay(", "damage_overlay_visible(",
        "damage_overlay_ok(", "RendererFramePixelEncoding::srgb"}, {"create_vulkan_renderer"}, 100);
  check(vk + "verify_test_support.cpp", {"paint_damage_workload(", "begin_pixel_capture(", "trace.completed_pass()",
        "pixels->rgba8!=expected.rgba8", "damage.verified", "damage_overlay_visible(", "slots[pass->image]",
        "slot.sequence.observe(", "changes_inside(pass->area,", "recovered!=7"}, {"DamageProfiler", "DamageQueries"}, 110);
  check(vk + "measure_test_support.cpp", {"paint_damage_workload(", "profiler.drain()", "profiler.retired()",
        "submitted_draws.total_count!=sample.draws", "memory.sample()", "damage_overlay_ok("}, {"request_pixel_capture",
        "begin_pixel_capture", "completed_pixel_capture", "vkDeviceWaitIdle"}, 75);
  check(vk + "plain_test_support.cpp", {"paint_damage_workload(", "balanced(snapshot->planned_draws,per_kind,layer)",
        "balanced(snapshot->submitted_draws,n,layer)", "damage_overlay_ok(", "if(partial&&!reduced)", "info.device_generation==1",
        "last_frame_pixels()", "damage.plain", "damage.return", "damage.end", "renderer->reset()"},
        {"DamageProfiler", "DamageTrace", "DamageMemorySampler", "DamageQueries", "begin_pixel_capture",
        "request_pixel_capture", "vkCmd", "vkQueue", "vkDeviceWaitIdle", "VulkanRendererState"}, 120);
  check(vk + "output_test_support.cpp", {"damage.begin", "damage.frame", "damage.end", "s.gpu_ns",
        "s.memory.local_bytes", "s.memory.nonlocal_bytes", "s.copies!=unsigned(upload)"}, {"vkCmd"}, 65);
  check("src/renderer/vulkan/vulkan_loader_windows_symbols.inc", {"vkGetDeviceProcAddr"},
        {"vkCmdWriteTimestamp", "vkGetQueryPoolResults", "vkCreateQueryPool"});
  check(dev + "measure_vulkan_damage.py", {"host.admit(", "identity(executable)", "exist_ok=False",
        "summarize(runs[0],runs[1:])", "--untraced", "plain.ORDER", "plain.parse", "files.check_saved(",
        "--mixed", "files.release_rows(", "files.byte_identity(commands,data)"},
        {"shell=True"}, 150);
  check(dev + "vulkan_damage_plain.py", {"damage.plain", "damage.return", "full_frames", "reduced_frames",
        "summarize_pairs(", "timing_metrics(", "workload_region("}, {"subprocess", "gpu_ns", "area_ratio", "tick_ps"}, 85);
  check("tests/ci/vulkan_damage_plain_fixture_test.py", {"plain-full", "plain-partial", "full_frames",
        "reduced_frames", "assertRaises(ValueError)"}, {"subprocess"}, 145);
  check(dev + "compare_vulkan_damage.py", {"driver.host.admit(", "driver.build_record(",
        "completed_log(", "driver.parse_run(data,", "summarize(runs[0],runs[1:])", "plain_identity", "profiled_identity",
        "'mixed'inleft", "'mixed'inright"},
        {"subprocess", "driver.record(", "driver.host.sample("}, 120);
  check(dev + "vulkan_damage_host.py", {"PowerGetActiveScheme", "SetThreadDpiAwarenessContext", "ac_line"},
        {"SetProcessDpiAwarenessContext"}, 95);
  check(dev + "vulkan_damage_samples.py", {"damage.verified", "damage.frame", "damage.end", "regional",
        "expected_region(row,last,", "images.get(row['image'])", "check_recovery(rows[run['warmup']:"},
        {"subprocess"}, 130);
  check(dev + "vulkan_damage_workload.py", {"workload_region(previous,step)", "history[row['image']]",
        "phase(last['i'])", "states[1]inPHASES[1:]", "states[0]==states[3]=='regional'"},
        {"subprocess", "host.sample(", "driver."}, 80);
  check("tests/ci/vulkan_damage_mixed_fixture_test.py", {"separate=True", "test_repeated_badge_step_is_not_an_overlay",
        "geometry", "text", "image", "both", "mixed=True"}, {"subprocess"}, 150);
  check("tests/ci/vulkan_damage_mixed_driver_fixture_test.py", {"self.child.assert_not_called()",
        "self.child.call_count,26", "test_geometry_cannot_verify_or_time_mixed"}, {"subprocess.run("}, 115);
  check(dev + "vulkan_damage_summary.py", {"ABBA", "sampled_peak_", "median_change_pct", "validate(verification,"},
        {"subprocess"}, 100);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
