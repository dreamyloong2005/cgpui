#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void boundary() {
  leaf("renderer_image_filter", "cgpui/renderer/image_filter.hpp",
       {"classImageFilter", "staticResult<Handle>create(", "support(", "renders()"});
  check("mcpp.toml", {"\"packages/image-filter\"", "\"tests/filters\""});
  check("packages/image-filter/mcpp.toml", {"cgpui.renderer=", "src/renderer/filter/*.cpp"},
        {"scene-pass", "cgpui.ui=", "cgpui.renderer-"});
  for (const std::string package : {"renderer", "ui", "renderer-vulkan", "renderer-dx12", "renderer-metal", "scene-pass"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.image-filter", "src/renderer/filter/"});
  check("src/renderer/filter/image_filter.cpp", {"ImageFilter::create(", "max_filter_pixels",
        "filter_programs()", "ImageFilter::support("}, {"scene_pass.hpp", "cgpui/ui/", "generated/"}, 90);
  check("src/renderer/filter/programs.cpp", {"filter_spirv.inc", "filter_dxil.inc", "kCgpuiMetalShaders"},
        {"scene_", "LoadLibrary", "slangc"}, 55);
  check("src/renderer/filter_submission.cpp", {"FilterSubmission::constants(", "record_render("},
        {"filter_programs(", "generated/", "ImageFilter::create("}, 60);
  check("src/renderer/renderer_image_validation.cpp", {"draw.filter&&(draw.scene", "draw.filter->width"});
  check("include/cgpui/renderer/renderer_commands.hpp", {"shared_ptr<constImageFilter>filter;"},
        {"image_filter.hpp", "FilterImageObserver"});
  check("src/ui/paint_filter.cpp", {"PaintList::draw_filter(", "draw_image(", ".image.filter="},
        {"upload_image(", "record_render(", "->rgba", "scene_pass.hpp"}, 55);
  check("src/ui/render_view_commands.cpp", {".filter=image.filter"});
  check("src/renderer/vulkan/shaders/filter.slang", {"Sampler2Dsource_image", "color.rgb*=color.a",
        "result.rgb/result.a", "tap(uv-delta)", "tap(uv+delta)"}, {"RWTexture", "RWBuffer"}, 65);
  check("src/renderer/metal/metal_scene_frame.mm", {"draw.scene"}, {"draw.filter", "metal_record_filter("});
}

void devices() {
  check("src/renderer/planning/filter_slots_internal.hpp", {"order_filter_slots(",
        "order_offscreen_slots<max_frame_filters>("},
        {"MTLTexture", "VkImage", "DXGI", "std::vector", "make_unique("}, 35);
  check("src/renderer/planning/offscreen_slots_internal.hpp", {"order_offscreen_slots(",
        "candidate.snapshot.lock()!=request", "reserved[j]", "std::swap(slots[i],slots[j])"},
        {"MTLTexture", "VkImage", "DXGI", "std::vector", "make_unique("}, 55);
  const Tokens excluded{"generated/", "filter_programs(", "cgpui/ui/", "upload_image(",
                         "tests/", "examples/", "scene_pass.hpp"};
  const std::string dx = "src/renderer/dx12/dx12_";
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(dx + "filter_internal.hpp", {"source,scratch,output", "weak_ptr<constImageFilter>"}, excluded, 75);
  check(dx + "filter_frame.cpp", {"max_filter_pixels", "!target.submitted", "record_render(",
        "order_filter_slots(", "target.submitted?target.width:0U"}, excluded, 140);
  check(dx + "filter_pipeline.cpp", {"FilterSubmission::programs(", "D3D12_TEXTURE_ADDRESS_MODE_CLAMP"}, excluded, 115);
  check(dx + "filter_targets.cpp", {"dx12_allocate_offscreen_texture(", "native_texture(", "FilterImage::output"},
        excluded, 110);
  check(dx + "offscreen_texture.cpp", {"CreateCommittedResource(", "CreateShaderResourceView(",
        "D3D12_RESOURCE_STATE_COPY_DEST", "D3D12_RESOURCE_STATE_RENDER_TARGET"}, excluded, 80);
  check(dx + "filter_record.cpp", {"CopyTextureRegion(", "observer->input_staged(", "DrawInstanced(", "D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE",
        "target.source.srv,target.horizontal", "target.scratch.srv,target.vertical"}, excluded, 110);
  check(dx + "presentation.cpp", {"dx12_record_offscreen_passes(", "dx12_publish_filter_passes("});
  check(dx + "offscreen_frame.cpp", {"dx12_record_filter_passes("});
  check(dx + "command_reuse_selection.cpp", {"image->filter"});
  check(vk + "filter_frame_internal.hpp", {"source,scratch,output", "weak_ptr<constImageFilter>"}, excluded, 75);
  check(vk + "filter_frame.cpp", {"max_filter_pixels", "record_render(", "order_filter_slots("}, excluded, 140);
  check(vk + "filter_pipeline.cpp", {"FilterSubmission::programs(", "vulkan_create_fullscreen_pass(",
        "vulkan_create_fullscreen_pipeline("}, excluded, 55);
  check(vk + "fullscreen_pipeline.cpp", {"VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT", "VK_ACCESS_SHADER_READ_BIT",
        "VK_FORMAT_FEATURE_TRANSFER_DST_BIT"}, excluded, 125);
  check(vk + "filter_targets.cpp", {"vulkan_memory(", "FilterImage::source", "FilterImage::scratch",
        "FilterImage::output", "vulkan_stage_image_bytes(", "observer->input_staged("}, excluded, 110);
  check(vk + "filter_recording.cpp", {"vkCmdCopyBufferToImage(", "vkCmdDraw(", "target.source,target.horizontal",
        "target.scratch,target.vertical"}, excluded, 110);
  check(vk + "command_recording.cpp", {"effects.filters->record(", "effects.scenes||effects.filters"});
  check(vk + "image_texture_frame.cpp", {"filters_.prepare(", "filters_.commit("});
  check(vk + "presentation.cpp", {"VulkanOffscreenPinspins{scenes_,filters_,meshes_,computes_,native_}"});
  check(vk + "offscreen_pins.cpp", {"filters.targets", "scenes.targets", "target.scheduled.reset()"},
        {"vkDestroy", "release(", "record_render("}, 40);
}

void probes() {
  check("tests/filters/mcpp.toml", {"[targets.lab_filter_probe]", "contract_test.cpp", "reference_test.cpp",
        "retirement_test.cpp", "slot_order_test.cpp"}, {"cgpui.scene-pass", "cgpui.scene3d"});
  check("tests/filters/slot_order_test.cpp", {"std::next_permutation(", "order_filter_slots(", "score(cache,requests)",
        "mask<16"}, {"create_renderer(", "MTLTexture", "windows.h"}, 115);
  check("tests/filters/sequence.cpp", {"compare(", "audit.stable(", "audit.drained(", "budgets("}, {}, 165);
  check("tests/filters/reference.cpp", {"Gridfilter(", "Pixelover("}, {"src/renderer", "ImageFilter"}, 140);
  check("tests/filters/native.cpp", {"info.software_adapter&&!software", "audit.drained(\"closed\")"});
  check("scripts/dev/check_filter_probe.py", {"require_validation(log)", "run('S2'", "timeout=60",
        "verify(result.stdout,args.backend,**policy)"}, {"shell=True"}, 50);
  check("scripts/dev/filter_evidence.py", {"defverify(", "reference(2,13441)", "drained('closed',10)",
        "staged('replacement',3,420)", "re.fullmatch("}, {"subprocess", "os.system("}, 95);
  check("tests/ci/filter_runner_fixture_test.py", {"test_vulkan_remains_default(",
        "test_status_and_timeout_precede_evidence(", "test_incompatible_options_never_launch("});
  check("scripts/dev/vulkan_probe.py", {"VK_LAYER_VALIDATE_SYNC", "SYNC-HAZARD", "Inserteddevicelayer"}, {}, 75);
  check("tests/ci/filter_validation_fixture_test.py", {"test_diagnostic_wins_over_pixels(", "test_residency_required("});
  check("tests/ci/shader_features_fixture_test.py", {"test_embedded_modules(", "check_device_features("});
  check("tests/renderer/mcpp.toml", {"vulkan_filter_recovery_test.cpp"});
  check("tests/renderer/vulkan_filter_recovery_test.cpp", {"pending.expired()", "VulkanLossSite::submit"});
  check("tests/renderer-dx12/mcpp.toml", {"dx12_filter_recovery_test.cpp"});
}
} // namespace

int main() try {
  boundary();
  devices();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
