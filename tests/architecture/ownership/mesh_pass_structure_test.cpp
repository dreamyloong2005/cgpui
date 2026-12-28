#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const std::string dx = "src/renderer/dx12/dx12_";
const std::string vk = "src/renderer/vulkan/vulkan_";
const Tokens isolated{"cgpui/ui/", "generated/", "examples/", "tests/", "upload_image(",
                      "DxcCreateInstance", "slangc", "scene_programs(", "filter_programs("};

void producer() {
  leaf("renderer_mesh_program", "cgpui/renderer/mesh_program.hpp", {"classMeshProgram", "staticResult<Handle>load("});
  leaf("renderer_mesh_pass", "cgpui/renderer/mesh_pass.hpp", {"classMeshPass", "structMeshLayout",
       "structMeshRange", "MeshBlend", "MeshDepth", "staticResult<Handle>create("});
  check("mcpp.toml", {"\"packages/mesh-pass\"", "\"tests/meshes\""});
  check("packages/mesh-pass/mcpp.toml", {"cgpui.renderer=", "src/renderer/mesh/*.cpp"},
        {"scene-pass", "image-filter", "cgpui.ui=", "cgpui.renderer-"});
  for (const std::string package : {"renderer", "ui", "renderer-vulkan", "renderer-dx12", "renderer-metal",
                                     "scene-pass", "image-filter"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.mesh-pass", "src/renderer/mesh/"});
  check("src/renderer/mesh/mesh_pass.cpp", {"MeshPass::create(", "valid_layout(", "valid_ranges(",
        "max_mesh_pixels", "std::isfinite("}, isolated, 125);
  check("src/renderer/mesh/mesh_program.cpp", {"ShaderPackage::mesh", "dxil_stage(", "spirv_stage("}, isolated, 45);
  check("src/renderer/shader_stages.cpp", {"dxil_stage(", "spirv_stage(", "opcode==17", "0x30494653"}, isolated, 110);
  check("src/renderer/effect_program.cpp", {"ShaderPackage::rectangle"}, isolated, 45);
  check("src/renderer/shader_package.cpp", {"\"CGEF\"", "\"CGMP\"", "checksum(data)"}, isolated, 85);
  check("src/renderer/mesh_submission.cpp", {"MeshSubmission::record_render(", "record_reuse(",
        "MeshProgram::spirv_vertex("}, {"MeshPass::create(", "MeshProgram::load(", "shader_package"}, 50);
  check("include/cgpui/renderer/renderer_commands.hpp", {"shared_ptr<constMeshPass>mesh;"},
        {"mesh_pass.hpp", "mesh_program.hpp", "MeshImageObserver"});
  check("src/renderer/renderer_image_validation.cpp", {"draw.mesh&&(draw.scene||draw.filter", "draw.mesh->width"});
  check("src/ui/paint_mesh.cpp", {"PaintList::draw_mesh(", "valid_offscreen_draw(", "draw_image(", ".image.mesh="},
        {"upload_image(", "record_render(", "->vertices"}, 45);
  check("src/ui/render_view_commands.cpp", {".mesh=image.mesh"});
  check("src/renderer/metal/metal_scene_frame.mm", {"draw.scene"}, {"draw.mesh", "metal_record_mesh("});
}

void attachments() {
  check(dx + "depth_target_internal.hpp", {"structDx12DepthTarget", "color;", "depth;"}, isolated, 55);
  check(dx + "depth_target.cpp", {"CreateDepthStencilView(", "CreateShaderResourceView("}, isolated, 115);
  check(dx + "depth_record.cpp", {"ClearDepthStencilView(", "D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE",
        "dx12_begin_depth_pass(", "dx12_end_depth_pass("}, isolated, 65);
  check(dx + "offscreen_frame.cpp", {"dx12_record_scene_passes(", "dx12_record_filter_passes(",
        "dx12_record_mesh_passes("}, isolated, 60);
  check(vk + "depth_pass_internal.hpp", {"structVulkanDepthTarget", "color,depth", "structVulkanDepthPass"}, isolated, 85);
  check(vk + "depth_targets.cpp", {"VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT", "VK_IMAGE_USAGE_SAMPLED_BIT",
        "vulkan_scene_image_allocated(", "vulkan_release_scene_image(", "MeshImageObserver"}, isolated, 140);
  check(vk + "depth_pass.cpp", {"vkCreateRenderPass(", "VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL",
        "VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT"}, isolated, 115);
  check(vk + "depth_pipeline.cpp", {"vkCreateGraphicsPipelines(", "pDepthStencilState=&depth"}, isolated, 75);
  check(vk + "depth_recording.cpp", {"vkCmdBeginRenderPass(", "vkCmdBindIndexBuffer("}, isolated, 65);
}

void devices() {
  check(dx + "mesh_internal.hpp", {":Dx12DepthTarget", "weak_ptr<constMeshPass>", "max_frame_meshes"}, isolated, 80);
  check(dx + "mesh_frame.cpp", {"max_mesh_pixels", "native_texture(", "record_render(", "record_reuse("}, isolated, 165);
  check(dx + "mesh_pipeline.cpp", {"dxil_vertex()", "dxil_fragment()", "MeshBlend::source_over",
        "D3D12_COLOR_WRITE_ENABLE_RED", "D3D12_COMPARISON_FUNC_LESS_EQUAL"}, isolated, 125);
  check(dx + "mesh_record.cpp", {"dx12_begin_depth_pass(", "SetGraphicsRoot32BitConstants(",
        "DrawIndexedInstanced(", "dx12_end_depth_pass("}, isolated, 85);
  check(dx + "presentation.cpp", {"dx12_record_offscreen_passes(", "dx12_publish_mesh_passes("});
  check(dx + "command_reuse_selection.cpp", {"image->mesh"});
  check(dx + "image_prepare.cpp", {"dx12_validate_mesh_budget("});
  check(vk + "mesh_frame_internal.hpp", {":VulkanDepthTarget", ":VulkanDepthPass", "weak_ptr<constMeshPass>"}, isolated, 85);
  check(vk + "mesh_frame.cpp", {"max_mesh_pixels", "max_frame_meshes", ".lock()", ".matches("}, isolated, 165);
  check(vk + "mesh_pipeline.cpp", {"spirv_vertex()", "spirv_fragment()", "VK_COMPARE_OP_LESS_OR_EQUAL",
        "MeshBlend::source_over"}, isolated, 115);
  check(vk + "mesh_recording.cpp", {"vkCmdDrawIndexed(", "vkCmdPushConstants(", "record_render(", "record_reuse("},
        isolated, 85);
  check(vk + "image_frame_sources.cpp", {"!draw.scene&&!draw.filter&&!draw.mesh"}, isolated, 65);
  check(vk + "image_texture_frame.cpp", {"meshes_.prepare(", "meshes_.commit("});
  check(vk + "command_recording.cpp", {"effects.meshes->record("});
  check(vk + "offscreen_pins.cpp", {"meshes.targets"});
}

void probes() {
  check("scripts/dev/pack_mesh.py", {"validate_reflection(", "check_spirv(", "check_dxil(", "b'CGMP'"}, {}, 140);
  check("scripts/dev/effects/mesh.slang", {"mesh_vertex(", "mesh_fragment(", "CGPUI_CLIP_Y_UP"}, {}, 55);
  check("tests/meshes/mcpp.toml", {"[targets.lab_mesh_probe]", "mesh_contract_test.cpp", "mesh_program_test.cpp",
        "mesh_paint_test.cpp", "mesh_probe_test.cpp", "recovery.cpp"}, {"cgpui.scene-pass", "cgpui.image-filter"});
  check("tests/meshes/sequence.cpp", {"draw_mesh(", "compare(", "audit.stable(", "audit.drained(", "budgets("}, {}, 165);
  check("tests/meshes/comparison.cpp", {"Pixelsample(", "check.match("}, {"->indices", "->vertices"}, 90);
  check("tests/meshes/recovery.cpp", {"dx12_remove_native_device(", "VulkanLossSite::submit", "diagnostic_same(",
        "ErrorCode::frame_retry_required", "extra->renders()"}, {}, 155);
  check("scripts/dev/check_mesh_probe.py", {"require_validation(log)", "run('S3'"}, {}, 70);
  check("scripts/ci/check_offscreen_consumers.py", {"inventory(", "mesh_payloads(", "mesh-pass", "image-filter"},
        {"subprocess", "os.system("}, 100);
}

} // namespace

int main() try {
  producer();
  attachments();
  devices();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
