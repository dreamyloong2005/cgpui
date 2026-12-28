#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void transport() {
  check("scripts/dev/pack_compute.py", {"compute_metal.compile_stage(", "single_target=ident",
        "entry_names=entries", "choices=BACKENDS", "'metal':('metal',3)"}, {}, 90);
  check("scripts/dev/shader_package.py", {"len(stages)", "entry_names", "magic==b'CGCP'"}, {}, 150);
  check("scripts/dev/compute_metal.py", {"validate_reflection(", "threadGroupSize", "thread_position_in_grid",
        "atomic_fetch_add_explicit", "kernel_name(group_size)", "KERNEL.sub(", "source_bytes(", "MAX_STAGE",
        "reflected_buffers(", "source_buffers("},
        {"subprocess", "ctypes"}, 125);
  check("scripts/dev/metal_bindings.py", {"reflected_buffers(", "descriptorTableSlot", "reflected_unused(",
        "source_buffers(", "required<=actual<=expected", "len(actual)!=len(fields)"}, {"subprocess", "ctypes"}, 55);
  check("scripts/dev/effects/compute_metal.slang", {"sums:register(u1)", "input_values:register(t0)",
        "compute_uniforms:register(b2)", "results:register(t0)", "compute_uniforms:register(b1)",
        "id.x>=compute_uniforms.input_count", "update.x<compute_uniforms.output_count",
        "InterlockedAdd(", "id:SV_DispatchThreadID", "id:SV_VertexID", "display_bin(bin,results[bin]"},
        {"Texture2D", "SamplerState"}, 55);
  check("tests/ci/compute_target_fixture_test.py", {"test_compile_only_the_requested_backend(",
        "test_msl_group_symbol_and_bindings(", "test_parameter_order_is_not_the_binding_contract(",
        "test_reflection_and_last_good(", "test_real_single_backend_compilers("},
        {}, 240);
  check("include/cgpui/renderer/compute_program.hpp", {"string_viewmetal_compute()const;",
        "string_viewmetal_vertex()const;", "string_viewmetal_fragment()const;",
        "std::array<std::vector<std::uint32_t>,6>stages_;"},
        {"Metal/Metal", "MTLBuffer", "utf8.hpp"}, 60);
  check("src/renderer/shader_stages.cpp", {"[[kernel]]", "compute_main_32(", "compute_main_64(", "compute_main_128("});
  check("src/renderer/compute/compute_program.cpp", {"detail::metal_stage(program->metal_compute(),compute,*threads)",
        "detail::metal_stage(program->metal_vertex(),vertex)", "detail::metal_stage(program->metal_fragment(),fragment)"});
  check("src/renderer/compute_submission.cpp", {"ComputeProgram::metal_compute()", "ComputeProgram::metal_vertex()",
        "ComputeProgram::metal_fragment()", "if(metal_)return{};"});
  check("src/renderer/compute/compute_pass.cpp", {"TARGET_OS_OSX", "RendererBackend::metal"});
  check("tests/compute/metal_fixture.hpp", {"stage(7,kernel)", "stage(8,vertex)", "stage(9,fragment)"}, {}, 60);
  check("tests/compute/compute_program_test.cpp", {"check_metal(size)", "rejects_damage(data)", "metal_kernel(640)"});
  check("tests/compute/compute_contract_test.cpp", {"metal_package(threads)", "TARGET_OS_OSX"});
  check("tests/render_graph/graph_target_test.cpp", {"single.metal_compute().empty()"});
  check("scripts/ci/check_scene_shader_payloads.py", {"'--compute-program'", "checked_program(stream,package,magic)",
        "'S4',b'CGCP','compute',args.compute_program", "args.platform!='macos'", "external_metal_payloads(package,magic)"});
  check("tests/ci/metal_payloads_fixture_test.py", {"test_external_metal_compute_sources_never_embedded(",
        "test_compute_program_requires_checked_metal_cgcp("});
  check("tests/ci/offscreen_target_fixture_test.py", {"test_metal_compute_never_selected_for_windows_or_linux("});
}

void renderer() {
  const std::string mt = "src/renderer/metal/metal_";
  const Tokens isolated{"cgpui/ui/", "generated/", "examples/", "tests/", "upload_image(", "slangc",
                        "waitUntilCompleted", "scene_programs(", "filter_programs(", "replaceRegion:"};
  check(mt + "compute_internal.hpp", {"weak_ptr<constComputePass>", "weak_ptr<constComputeProgram>",
        "MetalComputeTargetscommitted", "shared_ptr<std::atomic_bool>uploaded"}, isolated, 60);
  check(mt + "compute_reuse_internal.hpp", {"order_offscreen_slots<max_frame_computes>(",
        "slot.input_count==job.input.size()", "slot.output_count==job.output_count",
        "target.snapshot.lock()!=requests[i]", "target.uploaded.reset()", "next.swap(committed)"},
        {"Metal/Metal.h", "MTLTexture"}, 45);
  check(mt + "compute_pipeline.mm", {"entry.program.lock()", "compute_main_", "program->metal_compute()",
        "program->metal_vertex()", "program->metal_fragment()", "newComputePipelineStateWithFunction:",
        "maxTotalThreadsPerThreadgroup", "metal_make_color_pipeline(", "false,MTLPixelFormatRGBA8Unorm"}, isolated, 65);
  check(mt + "compute_targets.mm", {"MTLResourceStorageModePrivate", "native_texture(", "ComputeResource::input",
        "ComputeResource::sums", "ComputeResource::output", "metal_depth_attachment(", "target.uploaded->load()",
        "copyFromBuffer:staging", "addCompletedHandler:", "MTLCommandBufferStatusCompleted", "observer->input_uploaded(",
        "fillBuffer:target.sumsrange:NSMakeRange(0,target.sums.length)value:0"}, isolated, 90);
  check(mt + "compute_record.mm", {"ComputeSubmission::constants(", "sizeof(params)==32",
        "setBuffer:target.inputoffset:0atIndex:0", "setBuffer:target.sumsoffset:0atIndex:1",
        "setBytes:params.data()length:sizeof(params)atIndex:2", "dispatchThreadgroups:MTLSizeMake(job.groups,1,1)",
        "threadsPerThreadgroup:MTLSizeMake(job.program->group_size(),1,1)", "[computeendEncoding]",
        "MTLLoadActionClear", "MTLStoreActionStore", "setFragmentBuffer:target.sumsoffset:0atIndex:0",
        "setFragmentBytes:params.data()length:sizeof(params)atIndex:1", "vertexCount:3"}, isolated, 65);
  check(mt + "offscreen_frame.mm", {"renderer_validate_image_draw(", "metal_resolve_clip(",
        "maxThreadsPerThreadgroup.width", "maxBufferLength", "metal_encode_compute_passes("});
  check(mt + "pass_plan_internal.hpp", {"max_frame_computes"});
  check(mt + "pass_plan.cpp", {"MissingMetalcomputetarget", "max_compute_pixels", "max_compute_inputs"});
  check(mt + "compute_frame.mm", {"std::erase_if(", "metal_compute_pipeline(", "metal_assign_compute_targets(",
        "metal_prepare_compute_target(", "metal_record_compute(", "returntarget.output", "record_dispatch(",
        "ComputeCompletionObserver::current", "observer->record(targets.size(),commands.capture_requested)",
        "addCompletedHandler:", "report(completed.status==MTLCommandBufferStatusCompleted)"}, isolated, 110);
  check("src/renderer/compute_completion_observer_internal.hpp", {"ComputeCompletionObserver",
        "std::function<void(bool)>", "thread_local", "record("}, {"Metal/Metal.h", "tests/", "waitUntilCompleted"}, 30);
  check(mt + "image.mm", {"metal_compute_texture(commands.compute_targets,image)"});
  check(mt + "frame.mm", {"commands_.has_passes"}, {"ComputeSubmission::", "dispatchThreadgroups:",
        "setFragmentBuffer:", "fillBuffer:"}, 320);
  std::ifstream input(root / (mt + "frame.mm"));
  const std::string frame(std::istreambuf_iterator<char>{input}, {});
  std::size_t pos = 0;
  for (auto call : {"metal_encode_offscreen_passes(", "metal_upload_images(", "metal_observe_compute_completion(",
                    "command_buffer commit]",
                    "metal_publish_compute_passes("}) {
    pos = frame.find(call, pos);
    if (pos == frame.npos) throw std::runtime_error(std::string("compute submission order: ") + call);
  }
}

void probes() {
  check("tests/compute/mcpp.toml", {"metal_compute_reuse_test.cpp", "compute_probe_options_test.cpp", "renderer-metal",
        "[target.'cfg(os=\"macos\")'.test]discover=[\"metal_compute_pixel_test.mm\"]",
        "../support/offscreen_probe_options.cpp", "../support/offscreen_probe_window.cpp", "../support/offscreen_submission.cpp",
        "probe_options.cpp", "../support/frame_pool_macos.mm", "native_probe_loop_macos.mm",
        "image_marker_macos.mm", "win32_desktop_test_support.cpp", "completion.cpp", "compute_completion_test.cpp"});
  check("tests/compute/metal_compute_reuse_test.cpp", {"metal_assign_compute_targets(", "cases==24",
        "incompatible(", "late->store(true)", "snapshot.expired()", "make(65,17,32,33)"}, {"Metal/Metal.h"}, 125);
  check("tests/compute/metal_compute_pixel_test.mm", {"MetalPixelTestSurface", "ComputeProgram::load(bytes)",
        "[[kernel]]voidcompute_main_", "[[threads_per_threadgroup]]", "atomic_fetch_add_explicit(",
        "[[buffer(2)]]", "p.user.w!=59", "make(program(32)),make(program(64)),make(program(128))",
        "request_pixel_capture()", "metal_pixel_near(", "#errorreject_this_kernel",
        "ErrorCode::renderer_initialization_failed", "info.software_adapter", "->rgba8!=previous",
        "audit.bytes!=908", "audit.bytes!=1168", "audit.allocations!=9", "old->dispatches()!=2"},
        {"slangc", "generated/", "metal_kernel("}, 155);
  check("tests/compute/native.cpp", {"native_probe::probe_options(", "valid_programs(", "mark_texture",
        "DesktopTestAccess::try_exclusive", "if(!desktop.ready())return6;if(args->recovery)",
        "native_probe::run_offscreen_probe(", "completion.completed()"});
  check("tests/compute/completion.cpp", {"CompletionAudit::record(", "return[state](boolsuccess)",
        "compare_exchange_strong(", "std::ranges::any_of(batches_,waiting)", "frames==23", "dispatches==89",
        "uncaptured==12", "jobs==48"}, {"Metal/Metal.h", "waitUntilCompleted"}, 70);
  check("tests/compute/compute_completion_test.cpp", {"late_and_duplicate(", "after_teardown(",
        "Fault::missing_batch", "Fault::capture_order", "Fault::boundary_order", "std::threadworker"}, {}, 95);
  check("scripts/dev/compute_evidence.py", {"uncaptured_dispatches=48", "ifbackend=='metal'else"});
  check("tests/compute/probe_options.cpp", {"metal_compute()", "metal_vertex()", "metal_fragment()",
        "group_size()", "valid_programs("});
  check("tests/compute/sequence.cpp", {"wrong_target(", "Capture::reject_target", "native_probe::same_device(",
        "retained->rgba8==previous.rgba8", "dispatches()==17", "audit.uploads==12",
        "compute.targetrecovered=1dispatches=68input_bytes=0"}, {}, 165);
  check("tests/ci/compute_runner_fixture_test.py", {"test_vulkan_remains_default(", "test_native_arguments_and_policy(",
        "test_status_and_timeout_precede_evidence(", "test_incompatible_options_never_launch("});
  check("tests/ci/compute_validation_fixture_test.py", {"test_ordered_evidence_and_recovery(",
        "test_native_identity(", "test_diagnostics_win_over_success(", "test_metal_completion_required("});
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/compute"});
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
