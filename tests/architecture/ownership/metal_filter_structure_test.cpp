#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void ownership() {
  check("packages/image-filter/build.mcpp", {"target_is(\"macos\")", "metal_shaders(",
        "cgpui_filter_vertex", "cgpui_filter_fragment"}, {"cgpui_scene_", "cgpui_image_fragment"}, 20);
  check("packages/renderer-metal/build.mcpp", {"cgpui_image_fragment"}, {"cgpui_filter_"});
  check("packages/scene-pass/build.mcpp", {"cgpui_scene_fragment"}, {"cgpui_filter_"});
  check("src/renderer/filter/image_filter.cpp", {"RendererBackend::metal", "!shaders.metal_fragment.empty()"});
  check("src/renderer/metal/shaders/cgpui_filter.slang", {"register(t0)", "register(b0)",
        "source_image.GetDimensions(", "source_image.Load(int3(clamp(", "color.rgb*=color.a",
        "result.rgb/result.a", "tap(p-delta", "tap(p+delta"}, {"RWTexture", "SamplerState"}, 55);
  check("scripts/dev/compile_shaders.py", {"METAL_FILTER_SOURCE", "cgpui_filter_vertex",
        "cgpui_filter_fragment", "iffilter_onlyandscene_only:"});
  check("src/renderer/metal/generated/cgpui_filter_vertex.metal", {"[[vertex]]", "[[vertex_id]]",
        "cgpui_filter_vertex("}, {"[[buffer(", "[[texture(", "[[sampler("});
  check("src/renderer/metal/generated/cgpui_filter_fragment.metal", {"[[fragment]]", "[[position]]",
        "cgpui_filter_fragment(", "[[texture(0)]]", "[[buffer(0)]]", ".read("},
        {"[[buffer(1)]]", "[[texture(1)]]", "[[sampler("});
  check("tests/ci/metal_filter_compiler_fixture_test.py", {"test_filter_only(", "test_scene_only(",
        "test_all_metal(", "test_incompatible_flags(", "test_check_refuses_drift_and_missing_without_writing("});
  check("scripts/ci/check_scene_shader_payloads.py", {"include_metal=True", "require_macos_executable(",
        "data=data"}, {"subprocess"}, 110);
  check("scripts/ci/metal_shader_payloads.py", {"defmetal_payloads(", "defrequire_macos_executable(",
        "LC_BUILD_VERSION", "CPU_TYPE_ARM64", "PLATFORM_MACOS"}, {"subprocess", "ctypes"}, 85);
  check("tests/ci/metal_payloads_fixture_test.py", {"test_complete_sources_once_per_owner(",
        "test_thin_arm64_macos_only(", "test_foreign_stages(", "test_macos_requires_both_reference_pairs("});
}

void renderer() {
  const std::string mt = "src/renderer/metal/metal_";
  const Tokens isolated{"filter_programs(", "generated/", "metal_shaders_source.hpp", "tests/",
                        "examples/", "cgpui/ui/", "upload_image(", "waitUntilCompleted", "replaceRegion:"};
  check(mt + "filter_internal.hpp", {"weak_ptr<constImageFilter>", "MetalFilterCache",
        "MetalFilterTargetscommitted", "shared_ptr<std::atomic_bool>uploaded"}, isolated, 60);
  check(mt + "filter_reuse_internal.hpp", {"metal_assign_filter_targets(", "target.snapshot.lock()!=filter",
        "order_filter_slots(", "uploaded.reset()", "next.swap(committed)"}, {"Metal/Metal.h", "MTLTexture"}, 55);
  check(mt + "filter_pipeline.mm", {"FilterSubmission::programs(", "metal_compile_function(",
        "MTLPixelFormatRGBA8Unorm", "blendingEnabled=NO"}, isolated, 50);
  check(mt + "filter_targets.mm", {"MTLStorageModePrivate", "native_texture(", "FilterImage::source",
        "FilterImage::scratch", "FilterImage::output", "copyFromBuffer:staging", "addCompletedHandler:",
        "MTLCommandBufferStatusCompleted", "target.uploaded->load()", "observer->input_staged("}, isolated, 105);
  check(mt + "filter_record.mm", {"target.source,target.scratch", "target.scratch,target.output",
        "setFragmentBytes:", "setFragmentTexture:", "MTLStoreActionStore", "vertexCount:3"}, isolated, 65);
  check(mt + "pass_plan_internal.hpp", {"max_frame_filters"});
  check(mt + "pass_plan.cpp", {"max_filter_pixels"});
  check(mt + "offscreen_frame.mm", {"renderer_validate_image_draw(", "metal_resolve_clip(", "metal_encode_filter_passes("});
  check(mt + "filter_frame.mm", {"metal_assign_filter_targets(", "metal_record_filter(",
        "returntarget.output", "record_render("}, isolated, 100);
  check(mt + "image.mm", {"metal_filter_texture(commands.filter_targets,image)"});
  check(mt + "frame.mm", {"commands_.has_passes", "ErrorCode::frame_not_ready", "metal_publish_filter_passes("},
        {"newTextureWithDescriptor:", "FilterSubmission::", "setFragmentBytes:"}, 320);
  std::ifstream file(root / (mt + "frame.mm"));
  const std::string frame(std::istreambuf_iterator<char>{file}, {});
  std::size_t pos = 0;
  for (auto call : {"metal_encode_offscreen_passes(", "metal_upload_images(", "command_buffer commit]",
                    "metal_publish_filter_passes("}) {
    pos = frame.find(call, pos);
    if (pos == frame.npos) throw std::runtime_error(std::string("filter submission order: ") + call);
  }
  check(mt + "backdrop_blur.mm", {"blur.clipRect=MTLRegionMake2D(x0,y0,",
        "blur.offset=MPSOffset{static_cast<NSInteger>(x0),static_cast<NSInteger>(y0),0}"});
}

void verification() {
  check("tests/filters/mcpp.toml", {"metal_reuse_test.cpp", "renderer-metal", "frame_pool_macos.mm",
        "image_marker_macos.mm", "retirement_marker_macos.mm", "submission.cpp",
        "native_probe_loop_macos.mm", "win32_desktop_test_support.cpp"});
  check("tests/filters/metal_reuse_test.cpp", {"metal_assign_filter_targets(", "cases==24",
        "late->store(true)", "snapshot.expired()", "transposed"}, {"Metal/Metal.h"}, 115);
  check("tests/filters/contract_test.cpp", {"pack.metal_vertex.empty()==!metal"});
  check("tests/filters/native.cpp", {"native_probe::system_of(", "RendererBackend::metal",
        "native_probe::same_device(", "with_frame_pool(", "surface==\"cocoa\"",
        "DesktopTestAccess::try_exclusive", "if(!desktop.ready())return6;", "native_probe::guard_probe_exit()"});
  check("tests/filters/sequence.cpp", {"compare_replacement(", "audit.stable(2)", "Capture::none"});
  check("tests/filters/comparison.cpp", {"filter.replacementpixels=", "recolored()"});
  check("tests/support/frame_pool_macos.mm", {"with_frame_pool(", "@autoreleasepool"});
  check("tests/filters/submission.cpp", {"with_frame_pool(", "wait_for_test_frame(", "Capture::reject"});
  check("tests/filters/retirement.cpp", {"mark_texture", "Retirement::input_staged(", "Retirement::staged("});
  check("tests/scene3d/image_marker_macos.mm", {"if(objc_getAssociatedObject(texture,&key))returnfalse;"});
  check("tests/filters/retirement_marker_macos.mm", {"audit.stable(1)", "audit.drained(\"objc\")"});
  check("tests/ci/filter_validation_fixture_test.py", {"test_replacement_required("});
  check("tests/renderer/metal/metal_bootstrap_test.mm", {"pending.error().code!=cgpui::ErrorCode::frame_not_ready"});
  check("tests/renderer/metal/metal_backdrop_blur_pixel_test.mm", {"offset_backdrop(**renderer)",
        "channel_between(*pixels,54,38,0,0,5)"});
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/renderermetal_bootstrap_test",
        "test-ptests/renderermetal_backdrop_blur_pixel_test", "run-ptests/filterslab_filter_probe--metal"});
}
} // namespace

int main() try {
  ownership();
  renderer();
  verification();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
