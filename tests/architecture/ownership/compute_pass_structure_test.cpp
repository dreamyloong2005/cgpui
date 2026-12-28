#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const Tokens isolated{"cgpui/ui/", "generated/", "examples/", "tests/", "upload_image(", "request_pixel_capture(",
                      "DxcCreateInstance", "slangc", "scene_programs(", "filter_programs("};

void producer() {
  leaf("renderer_compute_program", "cgpui/renderer/compute_program.hpp",
       {"classComputeProgram", "staticResult<Handle>load(", "group_size()"});
  leaf("renderer_compute_pass", "cgpui/renderer/compute_pass.hpp",
       {"classComputePass", "structComputeDescriptor", "staticResult<Handle>create(",
        "conststd::vector<std::uint32_t>input;", "dispatches()"});
  check("mcpp.toml", {"\"packages/compute\"", "\"tests/compute\""});
  check("packages/compute/mcpp.toml", {"cgpui.renderer=", "src/renderer/compute/*.cpp"},
        {"cgpui.mesh-pass", "cgpui.scene-pass", "cgpui.image-filter", "cgpui.ui=", "cgpui.renderer-"});
  for (const std::string package : {"renderer", "ui", "renderer-dx12", "renderer-vulkan", "renderer-metal",
                                     "mesh-pass", "scene-pass", "image-filter"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.compute", "src/renderer/compute/"});
  check("src/renderer/compute/compute_program.cpp", {"ShaderPackage::compute", "dxil_stage(", "spirv_stage("},
        isolated, 55);
  check("src/renderer/compute/compute_pass.cpp", {"ComputePass::create(", "ComputePass::support(",
        "max_compute_pixels", "max_inputs", "max_outputs", "max_groups", "group_size()"}, isolated, 90);
  check("src/renderer/shader_package.cpp", {"\"CGCP\"", "checksum(data)"}, isolated, 85);
  check("src/renderer/shader_stages.cpp", {"ShaderStage::compute", "thread_dimensions(", "opcode==16",
        "opcode==331", "code=code.subspan(length)"}, isolated, 110);
  check("src/renderer/compute_submission_internal.hpp", {"max_frame_computes", "max_compute_inputs",
        "max_compute_pixels", "structComputeSubmission"}, isolated, 40);
  check("src/renderer/compute_submission.cpp", {"ComputeSubmission::constants(", "ComputeSubmission::record_dispatch(",
        "ComputeProgram::spirv_compute(", "ComputeProgram::dxil_compute("},
        {"ComputePass::create(", "ComputeProgram::load(", "shader_package", "generated/"}, 50);
  check("src/renderer/compute_resource_observer_internal.hpp", {"thread_localComputeResourceObserver*",
        "native_texture(", "vulkan_memory("}, isolated, 40);
}

void paint() {
  for (const auto* path : {"include/cgpui/renderer/renderer_commands.hpp", "include/cgpui/ui/paint.hpp"})
    check(path, {"shared_ptr<constComputePass>compute;"}, {"compute_pass.hpp", "compute_program.hpp",
          "ComputeResourceObserver", "ComputeSubmission"});
  check("src/renderer/renderer_image_validation.cpp", {"draw.compute&&(draw.scene||draw.filter||draw.mesh",
        "draw.compute->width", "draw.compute->height"});
  check("src/ui/paint_compute.cpp", {"PaintList::draw_compute(", "valid_offscreen_draw(", "draw_image(",
        ".image.compute="}, {"upload_image(", "->input", "record_dispatch("}, 45);
  check("src/ui/render_view_commands.cpp", {".compute=image.compute"});
  check("src/renderer/metal/metal_scene_frame.mm", {"draw.scene"}, {"draw.compute", "metal_record_compute("});
}

void dx12() {
  const std::string dx = "src/renderer/dx12/dx12_";
  check(dx + "compute_internal.hpp", {"weak_ptr<constComputePass>", "weak_ptr<constComputeProgram>",
        "max_frame_computes"}, isolated, 85);
  check(dx + "compute_frame.cpp", {"max_compute_pixels", "max_compute_inputs", "source.lock()",
        "dx12_prune_compute_pipelines(", "dx12_publish_compute_passes(", "record_dispatch("}, isolated, 165);
  check(dx + "compute_pipeline.cpp", {"dxil_compute()", "dxil_vertex()", "dxil_fragment()",
        "CreateComputePipelineState(", "CreateGraphicsPipelineState("}, isolated, 125);
  check(dx + "compute_resources.cpp", {"dx12_create_uav_buffer(", "dx12_allocate_offscreen_texture(",
        "native_texture(", "input_uploaded(", "ComputeResource::input", "ComputeResource::sums",
        "ComputeResource::output"}, isolated, 105);
  check(dx + "buffers.cpp", {"D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS", "dx12_create_uav_buffer("});
  check(dx + "compute_record.cpp", {"CopyBufferRegion(", "SetComputeRootUnorderedAccessView(", "Dispatch(",
        "D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE",
        "SetGraphicsRootShaderResourceView(", "ClearRenderTargetView(", "DrawInstanced("}, isolated, 90);
  check(dx + "command_reuse_selection.cpp", {"image->compute"});
  check(dx + "image_prepare.cpp", {"if(usage.computes)returndx12_validate_compute_budget(",
        "if(usage.scenes)", "if(usage.filters)", "if(usage.meshes)"});
  check(dx + "offscreen_frame.cpp", {"dx12_record_compute_passes("});
  check(dx + "textured_draw.cpp", {"dx12_compute_texture("});
  check(dx + "presentation.cpp", {"dx12_publish_compute_passes("}, {"CreateComputePipelineState(", ".Dispatch("});
  check(dx + "texture_reset.cpp", {"computes.reset()"});
}

void vulkan() {
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "compute_frame_internal.hpp", {"weak_ptr<constComputePass>", "weak_ptr<constComputeProgram>",
        "structVulkanComputeTarget", "structVulkanComputeFrame"}, isolated, 90);
  check(vk + "compute_frame.cpp", {"vulkan_compute_queue_supported(", "vulkan_compute_fits(",
        "max_frame_computes", "max_compute_pixels", "max_compute_inputs", "uploaded.lock()", "record_dispatch("},
        isolated, 165);
  check(vk + "compute_limits.cpp", {"VK_QUEUE_COMPUTE_BIT", "VK_QUEUE_GRAPHICS_BIT", "maxStorageBufferRange",
        "maxComputeWorkGroupCount", "maxComputeWorkGroupInvocations"}, isolated, 65);
  check(vk + "compute_pipeline.cpp", {"vkCreateComputePipelines(", "spirv_compute()", "spirv_vertex()",
        "spirv_fragment()", "vulkan_create_fullscreen_pipeline("}, isolated, 115);
  check(vk + "compute_descriptors.cpp", {"VK_DESCRIPTOR_TYPE_STORAGE_BUFFER", "VK_SHADER_STAGE_FRAGMENT_BIT",
        "VK_SHADER_STAGE_COMPUTE_BIT", "vkUpdateDescriptorSets("}, isolated, 90);
  check(vk + "compute_targets.cpp", {"vulkan_memory(", "input_uploaded(", "ComputeResource::input", "ComputeResource::sums",
        "ComputeResource::output", "VK_BUFFER_USAGE_STORAGE_BUFFER_BIT", "VK_BUFFER_USAGE_TRANSFER_DST_BIT"},
        isolated, 150);
  check(vk + "compute_recording.cpp", {"vkCmdFillBuffer(", "vkCmdPushConstants(", "vkCmdDispatch(",
        "vkCmdPipelineBarrier(", "VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_TRANSFER_WRITE_BIT",
        "VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_SHADER_READ_BIT", "vkCmdDraw("}, isolated, 90);
  check(vk + "fullscreen_pipeline.cpp", {"VK_ATTACHMENT_LOAD_OP_CLEAR", "VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL"});
  check(vk + "loader_windows_symbols.inc", {"vkCmdDispatch", "vkCmdFillBuffer", "vkCreateComputePipelines"});
  check(vk + "image_frame_sources.cpp", {"!draw.compute"});
  check(vk + "image_texture_frame.cpp", {"computes_.prepare(", "computes_.commit("});
  check(vk + "image_draw_recording.cpp", {"computes->texture("});
  check(vk + "command_recording.cpp", {"effects.computes->record("}, {"vkCmdDispatch(", "vkCmdFillBuffer("});
  check(vk + "offscreen_pins.cpp", {"computes.targets"});
  check(vk + "device_resources.cpp", {"computes_.release("});
}

void offline_and_probes() {
  check("scripts/dev/pack_compute.py", {"snapshot(", "contract.validate_reflection", "contract.check_spirv",
        "contract.check_dxil", "b'CGCP'"}, {}, 90);
  check("scripts/dev/compute_contract.py", {"validate_reflection(", "threadGroupSize", "check_spirv(",
        "check_dxil(", "b'PSV0'"}, {}, 165);
  check("scripts/dev/effects/compute.slang", {"thread.x>=push_constants.input_count",
        "update.x<push_constants.output_count", "InterlockedAdd(", "display_bin(bin,results[bin]"}, {}, 70);
  check("tests/ci/compute_pack_fixture_test.py", {"test_real_groups_and_last_good(",
        "test_final_dxil_thread_size_and_bindings(", "test_final_spirv_thread_size_and_bindings("});
  check("tests/compute/mcpp.toml", {"[targets.lab_compute_probe]", "cgpui.compute=", "compute_contract_test.cpp",
        "compute_program_test.cpp", "compute_paint_test.cpp", "compute_limits_test.cpp", "recovery.cpp",
        "comparison.cpp", "sequence.cpp"}, {"cgpui.mesh-pass", "cgpui.scene-pass", "cgpui.image-filter"});
  check("tests/compute/cases.hpp", {"retirement.hpp", "compare("}, {}, 40);
  check("tests/compute/retirement.hpp", {"AttachmentAudit<", "detail::ComputeResourceObserver", "input_uploaded("}, {}, 30);
  check("tests/compute/compute_paint_test.cpp", {"draw_compute(", "submit_paint_command_to_frame(",
        "renderer_validate_image_draw(", "dispatches()"}, {}, 110);
  check("tests/compute/compute_limits_test.cpp", {"vulkan_compute_queue_supported(", "vulkan_compute_fits("},
        {"vkCreateDevice(", "vkCreateInstance("}, 90);
  check("tests/compute/sequence.cpp", {"draw_compute(", "dispatches()", "compare(", "audit.stable(",
        "audit.drained(", "budgets("}, {}, 165);
  check("tests/compute/comparison.cpp", {"Pixelsample(", "item.bins[", "check.match("},
        {"src/renderer/", "ComputeSubmission", "->input"}, 110);
  check("tests/compute/recovery.cpp", {"dx12_remove_native_device(", "VulkanLossSite::submit", "diagnostic_same(",
        "VulkanLossSite::acquire,VK_TIMEOUT", "pending.expired()",
        "ErrorCode::frame_retry_required", "extra->dispatches()"}, {}, 165);
  check("scripts/dev/check_compute_probe.py", {"require_validation(log)", "run('S4'", "run_native('S4'",
        "parse_options(", "CGPUI_LINUX_BACKEND"}, {"subprocess", "os.system("}, 50);
  check("scripts/dev/compute_evidence.py", {"verify_events(", "compute\\.boundary", "inputs=1048576groups=16384",
        "dispatches=68", "uploads=17", "bytes=4213472", "drained('empty',5)", "drained('closed',9)"},
        {"subprocess", "os.system("}, 65);
  check("tests/ci/compute_validation_fixture_test.py", {"test_reject_incomplete_evidence("});
  check("scripts/ci/check_offscreen_consumers.py", {"tests-compute/lab_compute_probe", "compute_payloads(",
        "inventory("}, {"subprocess", "os.system("}, 100);
}
} // namespace

int main() try {
  producer();
  paint();
  dx12();
  vulkan();
  offline_and_probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
