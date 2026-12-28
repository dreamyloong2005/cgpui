#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const std::string mt = "src/renderer/metal/metal_";
const Tokens isolated{"cgpui/dock/", "cgpui/ui/", "tests/", "examples/", "generated/", "upload_image(",
                      "waitUntilCompleted", "waitUntilScheduled", "std::this_thread", "newCommandQueue",
                      "presentDrawable:", "commit]", "encodeSignalEvent:", "newLibraryWithSource:"};

void api() {
  leaf("renderer_external_metal", "cgpui/renderer/external_metal.hpp", {"structMetalImageRequest",
       "structMetalExternalImage", "void*texture=nullptr", "std::shared_ptr<void>lease",
       "ExternalImageCompletioncompleted", "void*event=nullptr", "make_metal_external_image("});
  check("include/cgpui/renderer/external_metal.hpp", {"external_image.hpp", "MetalImageProvider="},
        {"native_metal.hpp", "MTLCommandQueue", "CAMetalLayer", "MTLCommandBuffer"}, 45);
  check("mcpp.toml", {"\"packages/external-metal\"", "\"tests/external_metal\""});
  check("packages/external-metal/mcpp.toml", {"cgpui.native-pass=", "src/renderer/external_metal/*.cpp"},
        {"cgpui.native-metal", "cgpui.renderer-", "cgpui.external-", "cgpui.ui", "frameworks"}, 25);
  check("src/renderer/external_metal/external_metal.cpp", {"make_metal_external_image(", "NativeFactory::make("},
        {"Metal/Metal.h", "ExternalSubmission::"}, 20);
  check("src/renderer/native/native_pass.cpp", {"std::holds_alternative<MetalImageProvider>(recorder)"});
  check("src/renderer/external_submission.cpp", {"std::holds_alternative<MetalImageProvider>(fn)",
        "acquire_image<MetalImageProvider>", "image.event!=nullptr", "waiting_for_signal(image)"},
        {"Metal/Metal.h", "signaledValue", "encodeWaitForEvent:"}, 95);
  check("packages/renderer-metal/mcpp.toml", {"metal/metal_external_batch.cpp"}, {"cgpui.external-metal"});
}

void renderer() {
  check(mt + "external_batch_internal.hpp", {"std::optional<MetalExternalImage>",
        "std::array<MetalImport,max_frame_native_passes>"}, {"Metal/Metal.h", "std::vector"}, 30);
  check(mt + "external_batch.cpp", {"ExternalSubmission::acquire(", "ExternalSubmission::validate(",
        "prior->texture==image.texture", "reached==UINT64_MAX", "reached<image->value",
        "ExternalSubmission::waiting(*image)", "image.emplace()"}, isolated, 55);
  check(mt + "external_frame.mm", {"texture.device==device", "MTLTextureType2D", "MTLPixelFormatRGBA8Unorm",
        "texture.mipmapLevelCount==1", "texture.sampleCount==1", "MTLTextureUsageShaderRead",
        "MTLHazardTrackingModeUntracked", "!texture.parentTexture", "!texture.iosurface",
        "slot.output==texture", "MTLSharedEvent", "event.device!=device", "event.signaledValue",
        "batch.poll(counter)", "encodeWaitForEvent:eventvalue:image.value", "image.lease.get()",
        "cache.owner->discard()"}, isolated, 85);
  check(mt + "native_frame.mm", {"metal_prepare_external_images(", "slot.external=std::move(batch.imports[i])",
        "slot.output=nil", "cache.owner->commit()", "slot.external->texture"}, isolated, 75);
  check(mt + "native_reuse_internal.hpp", {"slot.external->lease", "slot.imported==ExternalSubmission::external(request)"},
        {"Metal/Metal.h"}, 55);
  check(mt + "native_record.mm", {"metal_record_external_image(", "if(!callbacks&&!images)return",
        "MetalExternalObserver::current", "observer->record(images,commands.capture_requested)", "pins->fill({})"},
        isolated, 80);
  check(mt + "frame.mm", {"MetalNativeCleanupcleanup{"}, {"MetalExternalImage", "encodeWaitForEvent:"}, 320);
  check(mt + "image.mm", {"metal_native_transparent(commands.native_targets,image.native_pass)"});
  check(mt + "diagnostics.mm", {"metal_native_transparent(native.committed,pass)", "culled_images+=skipped"});
}

void coverage() {
  check("tests/external_metal/mcpp.toml", {"cgpui.external-metal=", "CGPUI_EXTERNAL_METAL_PROBE",
        "metal_external_batch.cpp", "external_metal_contract_test.cpp", "external_metal_cache_test.cpp",
        "metal_external_batch_test.cpp", "external_metal_completion_test.cpp",
        "[targets.lab_metal_external_probe]kind=\"bin\"main=\"unsupported.cpp\"",
        "[target.'cfg(os=\"macos\")'.targets.lab_metal_external_probe]main=\"native.cpp\"",
        "provider_metal.mm", "queue_metal.mm", "../external_image/dock_scene.cpp", "frame_pool_macos.mm"},
        {"cgpui.native-metal", "external-vulkan", "external-dx12", "cgpui.scene3d"});
  check("tests/external_metal/unsupported.cpp", {"requiresmacOS", "return3;"}, {"return0;", "probe.hpp"}, 10);
  check("tests/ci/metal_member_fixture_test.py", {"test_portable_discovery(",
        "test_only_macos_selects_window_probe("}, {"subprocess"}, 65);
  check("tests/external_metal/external_metal_contract_test.cpp", {"aliases(", "cases==2560&&accepted==6",
        "ExternalSubmission::waiting(image)"}, {"Metal/Metal.h"}, 90);
  check("tests/external_metal/external_metal_cache_test.cpp", {"device->commit()", "device->discard()",
        "replacement.expired()", "submitted.produce("}, {"Metal/Metal.h"}, 125);
  check("tests/external_metal/metal_external_batch_test.cpp", {"std::ranges::reverse(jobs)",
        "point.reached=UINT64_MAX", "metal_native_pins(", "lease.expired()"}, {"Metal/Metal.h"}, 120);
  check("tests/external_metal/native.cpp", {"guard_probe_exit()", "same_device(", "!last->expired()",
        "!audit.completed()", "!=\"cocoa\"", "--queue", "::alarm(55);"}, {"Metal/Metal.h"}, 95);
  check("tests/external_metal/probe.cpp", {"with_frame_pool(", "stats->work.pending_draw_count",
        "stats->submitted_draws.image_count", "stats->dropped_resources.empty()", "previous==snapshot()"}, {}, 55);
  check("tests/external_metal/sequence.cpp", {"rejected_pair(", "hot-cache", "memory_order_release",
        "source->close()", "weak.expired()", "external.uncaptured", "counts->registry_id==cold->counts->registry_id"},
        {"Metal/Metal.h"}, 140);
  check("tests/external_metal/queue_cycle.cpp", {"writer->pending()", "renderer.resize(", "gate.expired()",
        "!channel->lease.expired()", "channel->handoff=true"}, {"Metal/Metal.h"}, 55);
  check("tests/external_metal/provider_metal.mm", {"MTLHazardTrackingModeTracked", "blitCommandEncoder",
        "copyFromBuffer:", "lease->texture", "id_seen==device.registryID"}, {"commit]", "waitUntilCompleted"}, 95);
  check("tests/external_metal/queue_metal.mm", {"newCommandQueue", "newSharedEvent", "encodeWaitForEvent:gate_",
        "encodeSignalEvent:done_", "commands_.status==MTLCommandBufferStatusCompleted", "image.lease=writer"},
        {"done_.signaledValue=1;", "waitUntilCompleted"}, 110);
  check("tests/external_metal/probe_completion.cpp", {"compare_exchange_strong(", "images==frames",
        "uncaptured==(queue_?1u:14u)"}, {"Metal/Metal.h"}, 80);
  check("tests/external_metal/external_metal_completion_test.cpp", {"Fault::capture_order", "Fault::image_counts",
        "after_teardown()"}, {}, 95);
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/external_metal",
        "run-ptests/external_metallab_metal_external_probe--metal--queue"});
  check("scripts/dev/check_metal_external_probe.py", {"run_native('S6externalMetal'", "verify_records(log,'S6'",
        "surface='cocoa',allow_software=False", "cycle()", "'hot-cache'", "frames=20images=20uncaptured_frames=14",
        "frames=2images=2uncaptured_frames=1", "'darwin'"}, {"subprocess", "os.system("}, 80);
  check("tests/ci/metal_external_probe_fixture_test.py", {"test_exact_sequence_in_each_mode(",
        "test_hardware_and_diagnostics(", "test_retirement_and_gpu_completion(", "MTL_DEBUG_LAYER"}, {}, 150);
  check("scripts/ci/check_scene_consumers.py", {"'external-metal':'src/renderer/external_metal'"});
  check("scripts/ci/check_metal_consumers.py", {"tests-external-metal/lab_metal_external_probe",
        "'--external'", "consumers[METAL_EXTERNAL_PROBE]=()"}, {"subprocess"}, 110);
  check("tests/ci/metal_external_consumers_fixture_test.py", {"test_eight_metal_consumers(",
        "test_external_probe_has_no_stage_payloads(", "test_external_metal_never_enters_windows_or_linux("}, {}, 100);
}
} // namespace

int main() try {
  api();
  renderer();
  coverage();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
