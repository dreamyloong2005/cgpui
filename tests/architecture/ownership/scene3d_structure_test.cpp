#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void packages() {
  check("mcpp.toml", {"\"packages/scene3d\"", "\"examples/scene3d\"", "\"tests/scene3d\""});
  check("packages/scene3d/mcpp.toml", {"cgpui.scene-pass=", "cgpui.renderer=", "cgpui.ui=", "../../src/scene3d/*.cpp"},
        {"cgpui.renderer-", "cgpui.platform-", "examples/", "tests/"});
  check("packages/scene-pass/mcpp.toml", {"cgpui.renderer=", "../../src/renderer/scene/*.cpp"},
        {"cgpui.ui=", "cgpui.renderer-", "cgpui.scene3d="});
  check("packages/scene-pass/build.mcpp", {"cgpui_scene_vertex", "cgpui_scene_fragment"});
  check("packages/renderer-metal/build.mcpp", {}, {"cgpui_scene_"});
  for (const std::string package : {"renderer", "ui", "renderer-vulkan", "renderer-dx12", "renderer-metal"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.scene3d", "src/scene3d/", "cgpui.scene-pass", "src/renderer/scene/"});
  check("tests/renderer/mcpp.toml", {"vulkan_scene_recovery_test.cpp"});
  check("tests/renderer-dx12/mcpp.toml", {"dx12_scene_recovery_test.cpp"});
  check("examples/scene3d/mcpp.toml", {"cgpui.scene3d=", "[targets.lab_scene3d]"});
  check("tests/scene3d/mcpp.toml", {"[targets.lab_scene3d_probe]", "[targets.lab_scene3d_targets]",
        "[test]", "discover=", "pass_test.cpp", "view_test.cpp", "keyboard_test.cpp", "lab_test.cpp"});
}

void neutral() {
  leaf("renderer_scene_pass", "cgpui/renderer/scene_pass.hpp",
       {"structSceneVertex", "classScenePass", "with_camera(", "clip_from_world"});
  leaf("scene3d_view", "cgpui/scene3d/view.hpp", {"classSceneView", "set_meshes(", "pick(", "structState;"});
  leaf("scene3d_model", "cgpui/scene3d/model.hpp", {"structMesh", "classPreparedModel", "retained_bytes("});
  check("include/cgpui/scene3d/model.hpp", {}, {"cgpui/ui/", "gltf.hpp", "cgpui/resources/"});
  const Tokens no_view{"cgpui/ui/", "cgpui/scene3d/", "vulkan/", "dx12/", "metal/", "examples/"};
  check("include/cgpui/renderer/scene_pass.hpp", {}, no_view);
  check("src/renderer/scene/scene_pass.cpp", {"ScenePass::create(", "ScenePass::with_camera(", "scene_programs("}, no_view, 165);
  check("src/renderer/scene/programs.cpp", {"scene_dxil.inc", "scene_spirv.inc", "kCgpuiMetalShaders"});
  check("src/renderer/scene_submission.cpp", {"SceneSubmission::programs("}, {"generated/", "scene_programs("});
  check("include/cgpui/renderer/renderer_commands.hpp", {"shared_ptr<constScenePass>"}, no_view);
  check("src/renderer/renderer_image_validation.cpp", {"draw.scene", "stride", "byte_size"});

  // Picking can use CPU geometry. Painting must submit a retained pass, not
  // generate a bitmap, emit substitute triangles or count a paint as a render.
  const Tokens no_bitmap{"upload_image(", "ImageUploadBatch", "std::vector<std::uint8_t>",
        "std::vector<std::byte>", "record_render(", "record_reuse(", "request_animation_frame(",
        "examples/", "tests/", "renderer/vulkan/", "renderer/dx12/", "renderer/metal/", "windows.h"};
  for (const auto& file : std::filesystem::directory_iterator(root / "src/scene3d")) {
    const auto name = file.path().filename().string();
    if (name.ends_with(".cpp") || name.ends_with(".hpp"))
      check("src/scene3d/" + name, {}, no_bitmap, name.ends_with(".cpp") ? 165 : 90);
  }
  check("src/scene3d/mesh.cpp", {"SceneView::set_meshes(", "PreparedModel::create(", "SceneView::set_model(",
                                  "ScenePass::create(", "with_camera("});
  check("src/scene3d/projection.cpp", {"SceneView::pick(", "SceneView::State::pick_index("});
  check("src/scene3d/input.cpp", {"SceneView::handle_event(", "s.keyboard(", "s.pick_index("});
  check("src/scene3d/controls.cpp", {"SceneView::State::keyboard(", "mesh_count(", "SceneView::append_elements("},
        {"ScenePass::create(", "pick_index(", "draw_scene(", "model->objects_", "upload_image("});
  check("src/scene3d/view.cpp", {"SceneView::paint(", ".draw_scene(", "with_camera("},
        {"ScenePass::create(", ".fill_rect(", ".draw_image("});
  check("src/ui/paint_scene.cpp", {"PaintList::draw_scene(", "draw_image(", ".image.scene"}, no_bitmap, 65);
  check("src/ui/render_view_commands.cpp", {"frame.draw_image(", ".scene=image.scene"});
  check("examples/scene3d/scene.hpp", {"cgpui/scene3d/view.hpp"}, {"src/", "internal.hpp"});
  check("examples/scene3d/paint.cpp", {".paint("}, {"src/", "upload_image(", "record_render("});
}

void models() {
  leaf("scene3d_gltf", "cgpui/scene3d/gltf.hpp", {"load_glb(", "load_gltf("});
  check("include/cgpui/scene3d/gltf.hpp", {"scene3d/model.hpp", "std::stop_token"},
        {"scene3d/view.hpp", "cgpui/ui/", "#include<filesystem>", "std::filesystem", "task_group.hpp"});
  check("mcpp.toml", {"\"packages/scene-gltf\"", "\"examples/scene_gltf\""});
  check("packages/scene-gltf/mcpp.toml", {"cgpui.scene3d=", "../../src/scene_gltf/*.cpp"},
        {"cgpui.devtools", "cgpui.platform-", "cgpui.renderer-"});
  for (const auto* path : {"packages/scene3d", "packages/scene-pass", "packages/renderer",
                           "packages/ui", "examples/scene3d"})
    check(std::string(path) + "/mcpp.toml", {}, {"scene-gltf", "src/scene_gltf/"});
  const Tokens offline{"fstream", "filesystem", "windows.h", "devtools/", "examples/",
                       "cgpui/platform/", "renderer/vulkan/", "renderer/dx12/", "renderer/metal/"};
  for (const auto& entry : std::filesystem::directory_iterator(root / "src/scene_gltf"))
    if (entry.is_regular_file()) check("src/scene_gltf/" + entry.path().filename().string(), {}, offline, 165);
  check("src/scene_gltf/container.cpp", {"load_glb(", "load_gltf("});
  check("src/scene_gltf/document.cpp", {"parse_json(", "mesh_transforms(", "geometry(", "bake_transform("},
        {"cofactors", "seen_nodes"});
  check("src/scene_gltf/nodes_internal.hpp", {"structTransform", "mesh_transforms(", "bake_transform("}, {}, 60);
  check("src/scene_gltf/nodes.cpp", {"local_transform(", "compose(", "seen_nodes", "seen_meshes", "check_cancelled("},
        {"append_vertices(", "cofactors"});
  check("src/scene_gltf/local_transform.cpp", {"rotation(", "signed_unit_value(", "\"matrix\""}, {"append_vertices("});
  check("src/scene_gltf/transform.cpp", {"cofactors", "has_area(", "std::swap(", "check_cancelled("},
        {"parse_json(", "read_textures("});
  check("tests/scene3d/mcpp.toml", {"gltf_nodes_test.cpp"});
  check("tests/scene3d/gltf_nodes_test.cpp", {"load_glb(", "load_gltf(", "view.pick(", "budgets("}, {}, 165);
  check("tests/scene3d/gltf_budget_test.cpp", {"expanded_budget(", "position_precision("}, {}, 165);
  check("tests/scene3d/gltf_cancel_test.cpp", {"mesh_transforms(", "bake_transform("});
  check("scripts/dev/scene_nested.py", {"defnest(", "children=", "matrix=", "pack_into("}, {}, 100);
  check("tests/ci/scene_nested_checks.py", {"defcheck_nested(", "POSITION", "NORMAL"}, {}, 100);
  check("scripts/dev/scene_fixture.py", {"boat.glb", "boat.gltf", "boat.bin"}, {}, 165);
  check("tests/ci/scene_fixture_test.py", {"test_encodings_agree(", "test_meshes("}, {}, 165);
  check(".github/workflows/phase-g-windows-linux.yml", {"*_fixture_test.py"});
  check("examples/scene_gltf/mcpp.toml", {"cgpui.scene-gltf=", "cgpui.resources=", "prepare.cpp",
                                        "jobs.cpp", "switch.cpp", "[targets.lab_scene_model]"});
  check("examples/scene_gltf/jobs.cpp", {"try_spawn_background_task(", "weak_from_this()",
        "runtime_shutdown_token()", "forget_completed_tasks()", "group.retire()", "queue.finish(", "queue.replace(",
        "cx.runtime.create_task_group()", "cx.current_window().runtime_id()", "target.active()", "target.request_render()"},
        {"fstream", "Viewer", "detach(", "cx.create_task_group()"}, 140);
  check("examples/scene_gltf/switch.cpp", {"DragDropped", "jobs_.cancel(", "jobs_.replace(", "prepare_preview("},
        {"fstream", "internal.hpp"}, 120);
  check("src/scene_gltf/container.cpp", {"check_cancelled(", "std::stop_token"});
  check("tests/scene3d/mcpp.toml", {"gltf_cancel_test.cpp", "jobs_test.cpp", "jobs_owner_test.cpp", "switch_test.cpp"});
  check("tests/scene3d/jobs_owner_test.cpp", {"WindowCloseRequested", "present_count", "task_group_count",
        "queued_task_count", "released.expired()"}, {}, 140);
  check("tests/scene3d/switch_test.cpp", {"dispatch_platform_event(", "DragDropped", "dispatch_keystroke("});
  check("tests/scene3d/model_probe.cpp", {"ModelChurn", "--stress", "churn.step("}, {}, 165);
  check("tests/scene3d/model_churn.hpp", {"texture_uploads()", "diagnostics_snapshot()", "old_atlas_.expired()"},
        {"request_capture(", "read_model(", "drain_task_completions("}, 130);
  check("examples/scene_gltf/file.cpp", {"load_glb(", "load_gltf("}, {"src/", "internal.hpp"});
  check("examples/scene_gltf/prepare.cpp", {"Viewer::prepare(", "prepare_preview(", "Model::create(", "set_model("},
        {"load_glb(", "load_gltf(", "fstream", "internal.hpp"}, 100);
  check("examples/scene_gltf/viewer.cpp", {"Viewer::paint("}, {"Viewer::prepare(", "fstream"}, 100);
  check("tests/scene3d/mcpp.toml", {"gltf_test.cpp", "gltf_json_test.cpp", "gltf_budget_test.cpp",
        "gltf_viewer_test.cpp", "[targets.lab_gltf_probe]"});
}

void backends() {
  const std::string dx = "src/renderer/dx12/dx12_";
  const std::string vk = "src/renderer/vulkan/vulkan_";
  const std::string mt = "src/renderer/metal/metal_";
  const Tokens isolated{"cgpui/scene3d/", "cgpui/ui/", "examples/", "tests/", "ImageUploadBatch", "upload_image("};
  const auto owner = [&](const std::string& path, Tokens required) {
    check(path, required, isolated, path.ends_with(".hpp") ? 90 : 165);
    check(path, {}, {"scene_dxil.inc", "scene_spirv.inc", "metal_shaders_source.hpp"});
  };
  // Color reuse belongs to the backend device, not the global image-id map.
  owner(dx + "scene_internal.hpp", {"weak_ptr<constScenePass>", ":Dx12DepthTarget"});
  owner(vk + "scene_frame_internal.hpp", {"weak_ptr<constScenePass>", ":VulkanDepthTarget", ":VulkanDepthPass"});
  owner(mt + "scene_internal.hpp", {"weak_ptr<constScenePass>", "depth", "color"});
  owner(dx + "scene_frame.cpp", {".lock()", "scene_width", "scene_height", "!target->published",
                                "record_render(", "record_reuse("});
  owner(dx + "scene_target.cpp", {"dx12_allocate_depth_target("});
  owner(dx + "scene_pipeline.cpp", {"SceneSubmission::programs(", "DepthEnable=TRUE", "D3D12_DEPTH_WRITE_MASK_ALL",
                                  "D3D12_COMPARISON_FUNC_LESS;"});
  owner(dx + "scene_record.cpp", {"dx12_begin_depth_pass(", "clip_from_world", "DrawIndexedInstanced(", "dx12_end_depth_pass("});
  check(dx + "presentation.cpp", {"dx12_record_offscreen_passes(", "dx12_publish_scene_passes("});
  check(dx + "offscreen_frame.cpp", {"dx12_record_scene_passes("});
  check(dx + "textured_draw.cpp", {"dx12_scene_texture("});

  owner(vk + "scene_frame.cpp", {".lock()", ".matches(", "pixel_width", "pixel_height"});
  owner(vk + "scene_targets.cpp", {"VulkanDepthTarget::release(", "atlas.release("});
  owner(vk + "scene_pass.cpp", {"VulkanDepthSource::scene", "VulkanDepthPass::release("});
  owner(vk + "scene_pipeline.cpp", {"SceneSubmission::programs(", "depthTestEnable=VK_TRUE", "depthWriteEnable=VK_TRUE",
                                   "VK_COMPARE_OP_LESS"});
  owner(vk + "scene_recording.cpp", {"!target.render", "clip_from_world", "vkCmdDrawIndexed(",
                                    "record_render(", "record_reuse("});
  check(vk + "image_texture_frame.cpp", {"scenes_.prepare(", "scenes_.commit("});
  check(vk + "command_recording.cpp", {"scenes->record("});
  check(vk + "image_draw_recording.cpp", {"scenes->texture("});

  owner(mt + "scene_frame.mm", {".lock()", "pixel_width", "pixel_height", "!target.render",
                               "record_render(", "record_reuse("});
  owner(mt + "scene_pipeline.mm", {"MTLCompareFunctionLess;", "depthWriteEnabled=YES", "MTLPixelFormatDepth32Float"});
  owner(mt + "depth.mm", {"MTLStorageModePrivate", "MTLTextureUsageShaderRead", "MTLTextureUsageRenderTarget",
                           "MTLStoreActionStore", "pass.depthAttachment.clearDepth=1.0;"});
  owner(mt + "scene_record.mm", {"metal_depth_attachment(", "metal_depth_pass(", "setDepthStencilState:",
                                "clip_from_world", "drawIndexedPrimitives:"});
  check(mt + "frame.mm", {"metal_encode_scene_passes(", "metal_publish_scene_passes("});
  check(mt + "image.mm", {"metal_scene_texture("});
}
} // namespace

int main() try {
  packages();
  neutral();
  models();
  backends();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
