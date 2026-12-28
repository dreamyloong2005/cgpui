#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const Tokens isolated{"cgpui/ui/", "tests/", "examples/", "generated/", "upload_image(", "request_pixel_capture(",
                      "slangc", "DxcCreateInstance", "filter_programs(", "scene_programs("};

// Resource availability depends on execution order, not just on the
// presence of every call. Do not constrain independent producers' order.
void before(const std::string& path, Tokens dependencies, const std::string& consumer) {
  std::ifstream stream(root / path);
  std::string source(std::istreambuf_iterator<char>{stream}, {});
  std::erase_if(source, [](char c) { return c == '\r' || c == '\n' || c == ' ' || c == '\t'; });
  const auto end = source.find(consumer);
  for (const auto& dependency : dependencies)
    if (end == source.npos || source.find(dependency) >= end)
      throw std::runtime_error(path + " requires " + dependency + " before " + consumer);
}

void recorder() {
  leaf("renderer_render_graph", "cgpui/renderer/render_graph.hpp", {"classGraphImage", "structGraphPass",
       "classGraphEncoder", "classRenderGraph", "weak_ptr<detail::GraphState>", "declare_pass(", "compile("});
  check("mcpp.toml", {"\"packages/render-graph\"", "\"tests/render_graph\""});
  check("packages/render-graph/mcpp.toml", {"cgpui.renderer=", "cgpui.mesh-pass=", "src/renderer/graph/*.cpp"},
        {"cgpui.image-filter", "cgpui.compute", "cgpui.scene-pass", "cgpui.ui=", "cgpui.renderer-"});
  for (const std::string package : {"renderer", "ui", "renderer-vulkan", "renderer-dx12", "renderer-metal",
                                     "mesh-pass", "compute", "image-filter", "scene-pass"})
    check("packages/" + package + "/mcpp.toml", {}, {"cgpui.render-graph", "src/renderer/graph/"});
  for (const auto* path : {"include/cgpui/renderer/renderer_commands.hpp", "include/cgpui/ui/paint.hpp"})
    check(path, {"shared_ptr<constMeshPass>mesh;"}, {"render_graph.hpp", "GraphEncoder", "GraphImage"});

  const std::string graph = "src/renderer/graph/";
  check(graph + "graph_internal.hpp", {"usingGraphCommand=std::variant", "structGraphSlot", "structGraphOrder",
        "std::array<GraphSlot,RenderGraph::max_images>"}, isolated, 65);
  check(graph + "graph_encoder.cpp", {"GraphState::owns(", "GraphState::writable(", "slot.declared",
        "slot.input.has_value()", "holds_alternative<std::monostate>", "GraphEncoder::dispatch(",
        "GraphEncoder::filter(", "GraphEncoder::draw(", "MeshSnapshot::capture(desc,true)"}, isolated, 115);
  check(graph + "graph_order.cpp", {"GraphState::order(", "Mark::visiting", "Mark::done", "limits.charge(",
        "extents[*slot.input]", "traversal.order.size!=size", "max_frame_meshes", "max_frame_filters",
        "max_frame_computes", "max_compute_inputs", "max_filter_pixels", "max_compute_pixels", "max_mesh_pixels"},
        isolated, 145);
  before(graph + "graph_order.cpp", {"visit(*slot.input)"}, "order.slots[order.size++]");
  check(graph + "render_graph.cpp", {"RenderGraph::declare_pass(", "pass.input->index_==pass.output.index_",
        "RenderGraph::compile(", "mesh->compute=", "mesh->filter=", "mesh->mesh=resolved[parent]", "reset();"},
        isolated, 115);
  before(graph + "render_graph.cpp", {"state_->order(outputs)"}, "newMeshPass(");
  check("src/renderer/mesh/mesh_snapshot_internal.hpp", {"structMeshSnapshot", "MeshDescriptorinfo;",
        "std::vector<float>vertices;"}, isolated, 45);
  check("src/renderer/mesh/mesh_pass.cpp", {"MeshSnapshot::capture(desc,false)", "desc.program->sampled()!=sampled",
        "compute_input(", "filter_input(", "mesh_input("}, isolated, 125);
  check("src/renderer/mesh/mesh_program.cpp", {"ShaderPackage::graph_mesh", "load_impl(package,false)"}, isolated, 45);
  check("src/renderer/shader_package.cpp", {"\"CGGM\"", "checksum(data)"}, isolated, 85);
  check("src/renderer/mesh_submission_internal.hpp", {"structMeshChain", "max_frame_meshes", "ordered()"},
        {"render_graph.hpp", "graph_internal.hpp", "std::vector"}, 55);
  check("src/renderer/mesh_chain.cpp", {"MeshChain::ordered()", "mesh_chain(", "chain.meshes[--chain.first]",
        "mesh_input", "filter_input", "compute_input"}, {"render_graph.hpp", "graph_internal.hpp", "std::vector"}, 50);
}

void dx12() {
  const std::string dx = "src/renderer/dx12/dx12_";
  check(dx + "image_prepare.cpp", {"detail::mesh_chain(", "chain.filter", "chain.compute",
        "dx12_validate_mesh_budget(", "dx12_validate_filter_budget(", "dx12_validate_compute_budget("});
  before(dx + "image_prepare.cpp", {"prepare_offscreen(state,draws)"}, "state.image_cache->invalidate(");
  before(dx + "offscreen_frame.cpp", {"dx12_record_filter_passes(", "dx12_record_compute_passes("},
         "dx12_record_mesh_passes(");
  check(dx + "compute_frame.cpp", {"detail::mesh_chain(", "max_compute_inputs", "max_compute_pixels"});
  check(dx + "filter_frame.cpp", {"detail::mesh_chain(", "max_filter_pixels"});
  check(dx + "mesh_frame.cpp", {"detail::mesh_chain(", "chain.ordered()", "std::ranges::find(seen,mesh)",
        "max_mesh_pixels", "meshes[i]->sampled()", "*assigned[i]", "dx12_record_mesh("}, isolated, 165);
  check(dx + "mesh_pipeline.cpp", {"D3D12_DESCRIPTOR_RANGE_TYPE_SRV", "D3D12_SHADER_VISIBILITY_PIXEL",
        "frame.sampled_root", "frame.root"}, isolated, 125);
  check(dx + "mesh_record.cpp", {"dx12_compute_texture(", "dx12_filter_texture(", "dx12_mesh_texture(",
        "SetDescriptorHeaps(", "SetGraphicsRootDescriptorTable(", "dx12_end_depth_pass("}, isolated, 85);
  before(dx + "mesh_record.cpp", {"SetGraphicsRootDescriptorTable("}, "DrawIndexedInstanced(");
  check(dx + "texture_reset.cpp", {"filters.reset()", "computes.reset()", "meshes.reset()"});
}

void vulkan() {
  const std::string vk = "src/renderer/vulkan/vulkan_";
  check(vk + "pass_plan_internal.hpp", {"structVulkanPassPlan", "max_frame_filters", "max_frame_computes",
        "max_frame_meshes", "std::array<Handle,Capacity>"}, {"std::vector", "render_graph.hpp"}, 60);
  check(vk + "pass_plan.cpp", {"VulkanPassPlan::collect(", "vulkan_resolve_clip_stack_scissor(",
        "detail::mesh_chain(", "chain.ordered()", "add(chain.filter,", "add(chain.compute,"}, isolated, 85);
  before(vk + "image_texture_frame.cpp", {"plan.collect(", "filters_.prepare(", "computes_.prepare("}, "meshes_.prepare(");
  before(vk + "image_texture_frame.cpp", {"meshes_.prepare("}, "vulkan_invalidate_retained_images(");
  before(vk + "command_recording.cpp", {"effects.filters->record(", "effects.computes->record("},
         "effects.meshes->record(");
  check(vk + "mesh_frame.cpp", {"VulkanPassPlan::add(", "max_mesh_pixels", "samples.bind(",
        "target.render=!exact||mesh->sampled()", "samples.release("}, isolated, 165);
  check(vk + "mesh_pipeline.cpp", {"samples.create(", "samples.layout", "samples.release("}, isolated, 115);
  check(vk + "mesh_samples.cpp", {"VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE", "VK_SHADER_STAGE_FRAGMENT_BIT",
        "mesh.filter_input", "mesh.compute_input", "mesh.mesh_input", "std::span{order}.first(i)",
        "VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL", "vkUpdateDescriptorSets(", "vkDestroyDescriptorPool("},
        {"VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER", "vkCreateSampler(", "vkCmdDraw("}, 125);
  check(vk + "mesh_recording.cpp", {"samples.order[i]", "vkCmdBindDescriptorSets(", "samples.sets[i]"}, isolated, 85);
  before(vk + "mesh_recording.cpp", {"vkCmdBindDescriptorSets("}, "vkCmdDrawIndexed(");
  for (const auto* owner : {"depth_pass.cpp", "fullscreen_pipeline.cpp"})
    check(vk + owner, {"VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT", "VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT",
          "VK_ACCESS_SHADER_READ_BIT"}, {"VK_DEPENDENCY_BY_REGION_BIT"});
  check(vk + "device_resources.cpp", {"filters_.release(", "computes_.release(", "meshes_.release("});
}

void tooling() {
  check("scripts/dev/pack_graph_mesh.py", {"mesh.validate_reflection(", "check_dxil(", "check_spirv(",
        "b'CGGM'", "graph_source"}, {}, 165);
  check("scripts/dev/effects/graph_mesh.slang", {"vk::binding(0,0)", "Texture2D<float4>graph_source",
        "graph_source.Load(", "mesh_fragment("}, {"SamplerState", "RWTexture"}, 65);
  check("scripts/ci/check_scene_consumers.py", {"'render-graph':'src/renderer/graph'"});
  check("scripts/ci/check_offscreen_consumers.py", {"tests-render-graph/lab_graph_probe", "inventory(",
        "graph_payloads(", "b'CGGM'", "check_consumer("}, {"subprocess", "os.system("}, 100);
  check("scripts/ci/offscreen_packages.py", {"external_payloads(", "read_envelope(stream,limit)",
        "offset<=len(data)<=limit", "checksum(stages[name])"}, {"subprocess", "os.system(", "stream.read("}, 80);
  check("scripts/ci/offscreen_reader.py", {"remaining=limit+1", "requested=min(size,remaining)", "stream.read(requested)"},
        {"subprocess", "os.system(", "stream.read()"}, 35);
  check("tests/ci/graph_consumers_fixture_test.py", {"test_s5_ownership_and_leaks(", "test_s5_stages_and_fixed_filters("});
  check("tests/ci/graph_mesh_pack_fixture_test.py", {"test_final_dxil_table(", "test_final_spirv_texture_and_fetch("});
}

void probes() {
  const std::string base = "tests/render_graph/";
  check(base + "mcpp.toml", {"[targets.lab_graph_probe]", "graph_contract_test.cpp", "graph_order_test.cpp",
        "graph_lifetime_test.cpp", "geometry.cpp", "sequence.cpp", "cases.cpp", "comparison.cpp", "recovery.cpp",
        "native.cpp", "cgpui.render-graph="}, {"cgpui.scene-pass"});
  check(base + "graph_contract_test.cpp", {"RenderGraph::load_mesh(", "graph.declare_pass(", "chain.ordered()",
        "graph.reset()", "fresh.expired()"});
  check(base + "graph_order_test.cpp", {"RenderGraph::max_images", "graph.compile(", "detail::mesh_chain("});
  check(base + "graph_lifetime_test.cpp", {"draw_mesh(", "abandoned.expired()", "producer.expired()",
        "submit_paint_command_to_frame("});
  check(base + "cases.cpp", {"graph.compile(outputs)", "encoder->dispatch(", "encoder->filter(",
        "MeshPass::create(", "encoder->draw("}, {"src/renderer/"}, 110);
  check(base + "comparison.cpp", {"Pixelfiltered(", "Pixelsample(", "check.match(", "graph.reference"},
        {"src/renderer/", "->input", "->rgba", "->params", "record("}, 90);
  check(base + "retirement.hpp", {"compute/retirement.hpp", "MeshImageObserver", "FilterImageObserver",
        "lab::scene3d::probe::mark_texture"}, {"compute/cases.hpp"}, 45);
  check(base + "sequence.cpp", {"draw_mesh(", "dispatches()", "renders()", "reuses()", "audit.drained(",
        "audit.compute.uploads", "budgets(", "invalidate_image(", "compare("}, {}, 165);
  check(base + "native.cpp", {"RenderGraph::load_mesh", "native_probe::run_offscreen_probe(",
        "lab::graph::sequence(", "lab::graph::recovery("}, {}, 100);
  check("tests/support/offscreen_probe_window.cpp", {"info.software_adapter", "info.fallback_reason",
        "info.backend!=expected", "same_device("}, {}, 70);
  check(base + "recovery.cpp", {"VulkanLossSite::acquire,VK_TIMEOUT", "VulkanLossSite::submit",
        "dx12_remove_native_device(", "ErrorCode::frame_retry_required", "diagnostic_same(", "check.match(",
        "dispatches()", "renders()"}, {}, 165);
  check("scripts/dev/check_graph_probe.py", {"require_validation(log)", "run('S5'"}, {}, 90);
}
} // namespace

int main() try {
  recorder();
  dx12();
  vulkan();
  tooling();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
