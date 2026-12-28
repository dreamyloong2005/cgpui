#include "scene_structure.hpp"

namespace {
using namespace scene_guard;
const std::string mt = "src/renderer/metal/metal_";
const Tokens isolated{"cgpui/ui/", "render_graph.hpp", "graph_internal.hpp", "generated/", "examples/",
                      "tests/", "upload_image(", "slangc", "waitUntilCompleted", "setFragmentSamplerState:"};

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

void transport() {
  check("scripts/dev/pack_graph_mesh.py", {"graph_mesh_metal.compile_stage(", "graph_mesh_metal.check_sources(files)",
        "single_target=ident", "choices=mesh.BACKENDS"}, {}, 165);
  check("scripts/dev/effects/graph_mesh_metal.slang", {"mesh_layout:register(b2)",
        "Texture2D<float4>graph_source:register(t0)", "graph_source.Load(int3(uint2(input.position.xy),0))"},
        {"SamplerState", "RWTexture"}, 55);
  check("scripts/dev/graph_mesh_metal.py", {"mesh_metal.validate_reflection(", "mesh_metal.source_bytes(",
        "check_read(", "check_sample_argument(text,fetch)", "unusedS5Metalsampleargument",
        "graph_source", "[[texture(0)]]", "MAX_STAGE", "mipzero"}, {"subprocess", "ctypes"}, 115);
  check("tests/ci/graph_mesh_target_fixture_test.py", {"test_compile_only_the_requested_backend(",
        "test_fragment_texture_and_mip(", "test_helper_must_use_the_sampled_argument(",
        "test_reflection_and_last_good(", "test_real_single_backend_compilers("},
        {}, 215);
  check("src/renderer/shader_stages.cpp", {"boolmetal_mesh_bindings(", "[[texture(0)]]",
        "fragment.contains(\".read(\")", "[[sampler("}, {"Metal/Metal.h", "slangc"}, 110);
  check("tests/render_graph/graph_target_test.cpp", {"verify(lab::graph::package(),RenderGraph::load_mesh,3)",
        "(*graph)->sampled()", "metal_stages(", "mesh_fixture::metal_package(vs,ps)"});
  check("scripts/ci/offscreen_metal.py", {"sampled=magic==b'CGGM'andname=='msl_ps'", "[[texture(0)]]",
        "'.read('notintext"}, {"subprocess", "ctypes"}, 40);
  check("scripts/ci/check_scene_shader_payloads.py", {"'--graph-program'", "'S5',b'CGGM','graph',args.graph_program"});
  check("tests/ci/resource_shader_fixture_test.py", {"test_metal_graph_requires_one_fragment_texture("});
  check("tests/ci/metal_payloads_fixture_test.py", {"test_external_metal_graph_sources_never_embedded(",
        "test_graph_program_requires_checked_metal_cggm("});
  check("tests/ci/offscreen_target_fixture_test.py", {"test_metal_graph_never_selected_for_windows_or_linux("});
}

void renderer() {
  check("packages/renderer-metal/mcpp.toml", {"metal/metal_pass_plan.cpp"}, {"cgpui.render-graph"});
  check(mt + "pass_plan_internal.hpp", {"structMetalPassPlan", "std::array<Handle,Capacity>",
        "max_frame_filters", "max_frame_computes", "max_frame_meshes"},
        {"Metal/Metal.h", "std::vector", "render_graph.hpp"}, 50);
  check(mt + "pass_plan.cpp", {"mesh_chain(root)", "add(chain.compute)", "add(chain.filter)", "chain.ordered()",
        "contains(meshes,mesh)", "max_compute_inputs", "validate_limits("}, isolated, 95);
  check(mt + "offscreen_frame.mm", {"commands.image_draws", "metal_reserve_mesh_pipelines(",
        "metal_mesh_depth(", "metal_ensure_filter_pipeline("}, isolated, 80);
  ordered(mt + "offscreen_frame.mm", {"renderer_validate_image_draw(", "metal_resolve_clip(", "plan.add(",
          "plan.validate_limits(", "metal_mesh_pipeline(", "metal_encode_compute_passes(",
          "metal_encode_filter_passes(", "metal_encode_mesh_passes("});
  check(mt + "graph_input_internal.hpp", {"mesh.filter_input", "mesh.compute_input", "mesh.mesh_input",
        "std::span{frame.mesh_targets}.first(index)", "target.snapshot.lock()==input", "target.width==mesh.width",
        "target.height==mesh.height", "source==frame.mesh_targets[index].color"}, {"Metal/Metal.h", "ImageDraw"}, 45);
  check(mt + "mesh_reuse_internal.hpp", {"target.render=mesh->sampled()||", "target.ready.reset()"});
  check(mt + "mesh_frame.mm", {"detail::metal_graph_input(commands,mesh,i)", "if(source==nil)"}, isolated, 75);
  ordered(mt + "mesh_frame.mm", {"metal_assign_mesh_targets(", "metal_graph_input(", "metal_record_mesh("});
  check(mt + "mesh_record.mm", {"setFragmentTexture:sourceatIndex:0", "if(mesh.sampled())return{};"}, isolated, 105);
  ordered(mt + "mesh_record.mm", {"setFragmentTexture:", "drawIndexedPrimitives:", "endEncoding]", "addCompletedHandler:"});
  check(mt + "frame.mm", {"if(image.filter||image.mesh||image.compute||image.native_pass)commands_.has_passes=true;"},
        {"mesh_chain(", "MetalPassPlan", "setFragmentTexture:", "metal_encode_mesh_passes("}, 320);
  check(mt + "depth.mm", {"MTLTextureUsageShaderRead", "MTLStoreActionStore"});
  check(mt + "diagnostics.mm", {"std::span<constRendererCommandBatch>batches",
        "renderer_add_draw_count(draws,key.primitive_kind,batch.command_count)",
        "metal_resolve_clip(framebuffer_size,key.clip_rect,key.clip_stack)", "culled_images+=batch.command_count",
        "submitted_draws.image_count-=culled_images", "std::max<std::size_t>(1,submitted_batches)"},
        {"batch_count-culled", "batches.size()-culled"}, 155);
}

void probes() {
  check("tests/render_graph/mcpp.toml", {"metal_pass_plan_test.cpp", "metal_pass_plan.cpp", "graph_probe_options_test.cpp",
        "graph_completion_test.cpp", "../compute/completion.cpp", "../support/frame_pool_macos.mm", "renderer-metal",
        "[target.'cfg(os=\"macos\")'.test]discover=[\"metal_graph_pixel_test.mm\"]"});
  check("tests/render_graph/metal_pass_plan_test.cpp", {"metal_graph_input(", "metal_assign_mesh_targets(",
        "cases==24", "wrong_targets(", "ComputePass::max_inputs", "validate_limits(", "verify_inputs("},
        {"Metal/Metal.h", "create_renderer("}, 190);
  check("tests/render_graph/metal_graph_pixel_test.mm", {"MetalPixelTestSurface", "MeshProgram::load(",
        "RenderGraph::load_mesh(lab::graph::metal_stages(vertex,sample))", "[[texture(0)]]",
        "src.read(uint2(position.xy),0).bgra", "image->filter(", "mesh->draw(", "graph.compile(outputs)",
        "request_pixel_capture()", "metal_pixel_near(", "#errorrejected", "renderer_initialization_failed",
        "->rgba8!=previous", "published(row,filter,3)", "info.software_adapter"}, {"slangc", "generated/"}, 170);
  check("tests/render_graph/native.cpp", {"graph_options(", "classify(", "DesktopTestAccess::try_exclusive",
        "if(!desktop.ready())return6;if(args.recovery)", "completion.completed()", "audit.unused()"}, {}, 100);
  check("tests/render_graph/probe_options.cpp", {"--reject-target", "missing_compute", "missing_plain",
        "missing_sampled", "metal_compute()", "metal_fragment()", "distinct("}, {}, 85);
  check("tests/compute/completion.cpp", {"frames==20", "dispatches==20", "jobs==12", "Workload::rejected_graph"});
  check("tests/render_graph/graph_completion_test.cpp", {"Fault::missing", "Fault::unexpected_job",
        "Fault::mixed_order", "rejected_graph"}, {}, 50);
  check("tests/render_graph/sequence.cpp", {"planned_draws.image_count==8", "submitted_draws.image_count==6",
        "work.pending_batch_count==1", "work.pending_draw_count==2"});
  check("tests/render_graph/target_rejection.cpp", {"history.planned_draws.image_count!=2",
        "history.submitted_draws.image_count!=1", "stats->work.planned_work!=history.work.planned_work"});
  check("tests/render_graph/metal_graph_pixel_test.mm", {"Mode::clipped", "work.submitted_work.batch_count==1",
        "work.submitted_work.command_count==1", "work.submitted_work.draw_count==0", "work.pending_draw_count==4"});
  check("scripts/dev/check_graph_probe.py", {"run_native('S5'", "require_validation(log)", "run('S5'",
        "--reject-target", "choices=('S3','S4','S5')"}, {"subprocess", "os.system("}, 75);
  check("scripts/dev/graph_evidence.py", {"verify_records(", "allocations(0,0,0)", "drained('empty',4,2,1)",
        "drained('closed',8,3,2)", "uploads=4bytes=2064", "uncaptured_dispatches=", "bitmap=retained"},
        {"subprocess", "os.system("}, 65);
  check("tests/ci/graph_evidence_fixture_test.py", {"test_ordered_records(",
        "test_hidden_dependencies_are_not_interchangeable(", "test_metal_hardware_and_completions(",
        "test_diagnostics_override_success("});
  check("tests/ci/graph_runner_fixture_test.py", {"test_native_and_reject_target(",
        "test_status_and_timeout_precede_evidence(", "test_incompatible_options_never_launch("});
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/render_graph"});
}
} // namespace

int main() try {
  transport();
  renderer();
  probes();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
