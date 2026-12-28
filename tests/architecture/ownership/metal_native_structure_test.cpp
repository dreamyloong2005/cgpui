#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const std::string mt = "src/renderer/metal/metal_";
const Tokens isolated{"cgpui/ui/", "examples/", "tests/", "generated/", "render_graph.hpp", "upload_image(",
                      "waitUntilCompleted", "presentDrawable:", "newCommandQueue", "newLibraryWithSource:",
                      "ExternalSubmission::", "setFragmentSamplerState:"};

void ordered(const std::string& path, Tokens steps) {
  std::ifstream file(root / path);
  const std::string text(std::istreambuf_iterator<char>{file}, {});
  std::size_t pos = 0;
  for (const auto& step : steps) {
    pos = text.find(step, pos);
    if (pos == text.npos) throw std::runtime_error(path + " missing or misordered: " + step);
    pos += step.size();
  }
}

void api() {
  leaf("renderer_native_metal", "cgpui/renderer/native_metal.hpp", {"structMetalNativeContext",
       "void*device;void*encoder;void*target;", "usingMetalNativeRecorder=void(*)(constMetalNativeContext&,void*)noexcept;",
       "make_metal_native_pass("});
  check("include/cgpui/renderer/native_metal.hpp", {"native_pass.hpp"},
        {"MTLCommandBuffer", "MTLCommandQueue", "CAMetalLayer", "external_", "Provider"}, 35);
  check("mcpp.toml", {"\"packages/native-metal\"", "\"tests/native_metal\""});
  check("packages/native-metal/mcpp.toml", {"cgpui.native-pass=", "src/renderer/native_metal/*.cpp"},
        {"cgpui.renderer-", "cgpui.ui", "native-dx12", "native-vulkan", "frameworks"}, 30);
  check("src/renderer/native_metal/native_metal.cpp", {"make_metal_native_pass(", "NativeFactory::make("},
        {"Metal/Metal.h", "NativeSubmission::"}, 25);
  check("src/renderer/native/native_pass.cpp", {"TARGET_OS_OSX", "std::holds_alternative<MetalNativeRecorder>(recorder)",
        "RendererBackend::metal"}, {"MTLDevice"}, 75);
  check("src/renderer/native_state_internal.hpp", {"MetalNativeRecorder,"}, {"MTLTexture"});
  check("src/renderer/native_submission.cpp", {"constMetalNativeContext&context",
        "std::get<MetalNativeRecorder>(state.recorder)"}, {"MTLCommandQueue", "Metal/Metal.h"});
  check("scripts/ci/check_scene_consumers.py", {"'native-metal':'src/renderer/native_metal'"});
  check("tests/ci/offscreen_consumers_fixture_test.py", {"test_native_adapters_are_independent(", "'native-metal'"});
}

void renderer() {
  check(mt + "native_internal.hpp", {"NativePass::Handlepass", "MetalNativeTargetscommitted",
        "shared_ptr<detail::NativeDevice>owner", "boolclosed=false"}, isolated, 50);
  check(mt + "native_reuse_internal.hpp", {"order_offscreen_slots<max_frame_native_passes>(",
        "slot.pass->width!=pass->width", "slot.pass->height!=pass->height", "slot.pass=pass",
        "metal_native_pins(", "next.swap(committed)"}, {"Metal/Metal", "MTLTexture"}, 55);
  check(mt + "pass_plan.cpp", {"contains(native,pass)", "append(native,pass,max_native_pixels)",
        "Metalnativepasstargetbudgetexceeded"}, isolated, 95);
  check(mt + "offscreen_frame.mm", {"plan.add(draw.native_pass)", "plan.native.requests()",
        "metal_prepare_native_targets("}, isolated, 80);
  ordered(mt + "offscreen_frame.mm", {"renderer_validate_image_draw(", "metal_resolve_clip(", "plan.add(draw.native_pass)",
          "metal_prepare_native_targets(", "metal_encode_compute_passes("});
  check(mt + "native_frame.mm", {"cache.closed=true", "cache.owner.reset()", "cache.committed.clear()",
        "detail::NativeImageObserver::current", "native_texture(", "MTLPixelFormatRGBA8Unorm",
        "slot.pass==pass", "cache.committed.swap(targets)"}, isolated, 75);
  ordered(mt + "native_frame.mm", {"if (cache.closed)", "NativeSubmission::bind(", "metal_assign_native_targets(",
          "metal_depth_attachment("});
  check(mt + "native_record.mm", {"MTLLoadActionClear", "MTLClearColorMake(0,0,0,0)", "MTLStoreActionStore",
        "(__bridgevoid*)encoder", "(__bridgevoid*)slot.output", "metal_native_pins(targets)",
        "if(!slot.external)++callbacks", "observer->record(callbacks,commands.capture_requested)", "addCompletedHandler:",
        "pins->fill({})", "MTLCommandBufferStatusCompleted"}, isolated, 80);
  ordered(mt + "native_record.mm", {"renderCommandEncoderWithDescriptor:", "setViewport:", "setScissorRect:",
          "NativeSubmission::record(", "endEncoding]"});
  check(mt + "device.mm", {"~MetalRenderer()", "metal_close_native_passes(state_->native)"});
  check(mt + "image.mm", {"metal_native_texture(commands.native_targets,image.native_pass)"});
  check(mt + "frame.mm", {"image.native_pass"}, {"NativeSubmission::", "newTextureWithDescriptor:"}, 320);
  ordered(mt + "frame.mm", {"metal_encode_offscreen_passes(", "metal_encode_scene_passes(", "metal_record_native_passes(",
          "metal_upload_images(", "metal_encode_frame_draw(", "metal_pin_native_passes(", "command_buffer commit]",
          "metal_publish_native_passes("});
}

void probes() {
  check("tests/native_metal/mcpp.toml", {"native_metal_binding_test.cpp", "metal_native_slots_test.cpp",
        "metal_native_plan_test.cpp", "metal_pass_plan.cpp"}, {"renderer-metal", "cgpui.app", "cgpui.ui"});
  check("tests/native_metal/native_metal_binding_test.cpp", {"ExternalSubmission::external(*pass)",
        "NativeSubmission::bind(", "Owneralias(first.get()", "NativeSubmission::record(*pass,MetalNativeContext{",
        "weak.expired()"}, {"Metal/Metal.h"}, 95);
  check("tests/native_metal/metal_native_slots_test.cpp", {"metal_assign_native_targets(", "cases==24", "old.expired()",
        "transposed", "next[0].pass==transposed[0]"}, {"Metal/Metal.h"}, 110);
  check("tests/native_metal/metal_native_plan_test.cpp", {"budgets()", "in_flight()", "metal_native_pins(",
        "detail::max_native_pixels", "replacement.expired()"}, {"Metal/Metal.h"}, 90);
  check("tests/native_pass/mcpp.toml", {"[target.'cfg(not(os=\"macos\"))'.dependencies]cgpui.native-vulkan=",
        "[target.'cfg(os=\"macos\")'.dependencies]cgpui.renderer-metal=", "cgpui.native-metal=", "probe_metal.mm", "probe_window.cpp",
        "probe_completion.cpp", "native_completion_test.cpp", "frame_pool_macos.mm", "image_marker_macos.mm",
        "native_probe_loop_macos.mm"});
  check("tests/native_pass/test_adapter.hpp", {"TARGET_OS_OSX", "make_pass=cgpui::make_metal_native_pass",
        "make_pass=cgpui::make_vulkan_native_pass"}, {"Metal/Metal.h", "vulkan/vulkan", "<vulkan.h>"}, 30);
  check("tests/native_pass/probe_metal.mm", {"__bridgeid<MTLDevice>", "__bridgeid<MTLRenderCommandEncoder>",
        "__bridgeid<MTLTexture>", "make_metal_native_pass(", "MTLPixelFormatRGBA8Unorm", "setScissorRect:",
        "setViewport:", "drawPrimitives:", "newLibraryWithSource:", "p.registry_id=device.registryID"},
        {"endEncoding", "commit]", "waitUntilCompleted"}, 105);
  check("tests/native_pass/native.cpp", {"guard_probe_exit(", "mark_texture", "with_frame_pool(",
        "DesktopTestAccess::try_exclusive", "if(!desktop.ready())return6;if(recover)", "completion.completed()",
        "pending.expired()", "released(pending)", "released(stale)", "fresh.state->registry_id!=first_id"}, {}, 135);
  check("tests/native_pass/probe_window.cpp", {"backend_name(info.backend)", "device_generation", "info.software_adapter"});
  check("tests/native_pass/probe_frame.cpp", {"with_frame_pool(", "wait_for_test_frame(", "request_pixel_capture()",
        "stats->work.pending_draw_count!=1"}, {}, 155);
  check("tests/native_pass/probe_completion.cpp", {"frames==18", "callbacks==66", "uncaptured==13", "jobs==49",
        "compare_exchange_strong("}, {"Metal/Metal.h"}, 85);
  check("tests/native_pass/native_completion_test.cpp", {"after_teardown(", "late_and_duplicate(",
        "Fault::capture_order", "Fault::callback_order"}, {}, 95);
  check("scripts/dev/check_native_probe.py", {"require_validation(log)", "run('S6'", "run_native('S6'",
        "choices=SURFACES", "Metalrequireshardware"}, {"subprocess", "os.system("}, 60);
  check("scripts/dev/native_evidence.py", {"verify_records(log,'S6'", "frames=18callbacks=66uncaptured_frames=13",
        "uncaptured_callbacks=49failed=0pending=0ok=1", "foreign-device", "retired('reopened',9)"}, {}, 50);
  check("tests/ci/native_backend_fixture_test.py", {"test_ordered_records(", "test_metal_hardware_and_completions(",
        "test_backend_runner(", "MTL_DEBUG_LAYER", "test_incompatible_options_never_launch("}, {}, 150);
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/native_metal", "test-ptests/native_pass",
        "MTL_DEBUG_LAYER=1\"$mcpp\"run-ptests/native_passlab_native_probe--metal"});
  check("scripts/ci/check_metal_consumers.py", {"WITH_GRAPH", "NATIVE_PROBE", "probe_metal.mm",
        "external_metal_payloads(", "require_metal=True", "check_consumer(", "compute_main_128",
        "s6_vertex", "s6_fragment", "info.st_ino"}, {"subprocess", "os.system("}, 110);
  check("tests/ci/metal_consumers_fixture_test.py", {"test_seven_native_consumers(",
        "test_external_stages_never_embedded(", "test_native_inline_ownership(",
        "test_reject_wrong_program_sets("}, {}, 170);
}
} // namespace

int main() try {
  api();
  renderer();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
