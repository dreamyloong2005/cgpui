#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void transport() {
  check("scripts/dev/pack_mesh.py", {"mesh_metal.check_sources(files)", "mesh_metal.compile_stage(",
        "single_target=ident", "choices=BACKENDS", "'metal':('metal',3)"}, {"graph_mesh"}, 140);
  check("scripts/dev/effects/mesh_metal.slang", {"StructuredBuffer<float>mesh_vertices:register(t0)",
        "mesh_uniforms:register(b1)", "mesh_layout:register(b2)", "mesh_uniforms:register(b0)",
        "vertex_id:SV_VertexID", "mesh_vertex(", "mesh_fragment(", "saturate(color.a)"},
        {"Texture2D", "RWBuffer", "SamplerState"}, 55);
  check("scripts/dev/mesh_metal.py", {"validate_reflection(", "source_bytes(", "RESERVED.search(",
        "elementStride=16", "uniformStride=16", "structuredBuffer", "source_buffers(", "reflected_unused(",
        "('mesh_vertices','mesh_uniforms','mesh_layout')", "vertex_id", "MAX_STAGE"},
        {"subprocess", "ctypes"}, 105);
  check("tests/ci/mesh_target_fixture_test.py", {"test_compile_only_the_requested_backend(",
        "test_msl_transport_and_extra_bindings(", "test_real_single_backend_compilers(",
        "test_real_metal_unused_params(", "test_reserved_transport_in_include_keeps_last_good("});
  check("include/cgpui/renderer/mesh_program.hpp", {"string_viewmetal_vertex()const;",
        "string_viewmetal_fragment()const;"}, {"Metal/Metal", "MTLBuffer", "utf8.hpp"}, 65);
  check("src/renderer/mesh/mesh_program.cpp", {"detail::metal_stage(program->metal_vertex(),vertex)",
        "detail::metal_stage(program->metal_fragment(),fragment)", "load_shader_package(package,kind,stages)",
        "metal_mesh_bindings(program->metal_vertex(),program->metal_fragment(),sampled)"});
  check("src/renderer/mesh_submission.cpp", {"MeshProgram::metal_vertex()", "MeshProgram::metal_fragment()",
        "if(metal_)return{};"});
  check("src/renderer/mesh/mesh_pass.cpp", {"TARGET_OS_OSX", "RendererBackend::metal"});
  check("tests/meshes/mesh_program_test.cpp", {"check_metal()", "rejects_damage(data)", "metal_fragment()"});
  check("tests/render_graph/graph_target_test.cpp", {"RenderGraph::load_mesh(metal)", "single.metal_vertex().empty()"});
  check("scripts/ci/check_scene_shader_payloads.py", {"'--mesh-program'", "checked_program(stream,package,magic)",
        "'S3',b'CGMP','mesh',args.mesh_program", "args.platform!='macos'", "external_metal_payloads(package,magic)"});
  check("tests/ci/metal_payloads_fixture_test.py", {"test_external_metal_mesh_sources_never_embedded(",
        "test_mesh_program_requires_checked_metal_cgmp("});
  check("tests/ci/offscreen_target_fixture_test.py", {"test_metal_mesh_never_selected_for_windows_or_linux("});
}

void renderer() {
  const std::string mt = "src/renderer/metal/metal_";
  const Tokens isolated{"cgpui/ui/", "generated/", "examples/", "tests/", "upload_image(",
                        "slangc", "waitUntilCompleted", "scene_programs(", "filter_programs("};
  check(mt + "mesh_internal.hpp", {"weak_ptr<constMeshPass>", "weak_ptr<constMeshProgram>",
        "MetalMeshTargetscommitted", "shared_ptr<std::atomic_bool>ready"}, isolated, 65);
  check(mt + "mesh_reuse_internal.hpp", {"order_offscreen_slots<max_frame_meshes>(",
        "target.snapshot.lock()!=mesh", "!target.ready->load()", "target.ready.reset()", "next.swap(committed)"},
        {"Metal/Metal.h", "MTLTexture"}, 45);
  check(mt + "mesh_pipeline.mm", {"std::erase_if(", "entry.program.lock()", "mesh.program->metal_vertex()",
        "mesh.program->metal_fragment()", "MTLColorWriteMaskBlue", "MeshBlend::source_over",
        "MTLBlendFactorOneMinusSourceAlpha", "MTLCompareFunctionLessEqual", "MTLCompareFunctionAlways",
        "depthWriteEnabled=mesh.depth_write"}, isolated, 100);
  check(mt + "mesh_record.mm", {"metal_depth_attachment(", "native_texture(", "MeshImage::color", "MeshImage::depth",
        "metal_depth_pass(", "setDepthStencilState:", "stride/4,position/4,color/4",
        "setVertexBuffer:vertices", "setVertexBytes:layout", "setFragmentBytes:mesh.params.data()",
        "drawIndexedPrimitives:", "indexBufferOffset:range.first_index*sizeof(std::uint32_t)",
        "addCompletedHandler:", "MTLCommandBufferStatusCompleted"}, isolated, 105);
  check(mt + "offscreen_frame.mm", {"renderer_validate_image_draw(", "metal_resolve_clip(", "metal_encode_mesh_passes("});
  check(mt + "pass_plan_internal.hpp", {"max_frame_meshes"});
  check(mt + "pass_plan.cpp", {"MissingMetalmeshtarget", "max_mesh_pixels"});
  check(mt + "mesh_frame.mm", {"mesh.sampled()", "metal_assign_mesh_targets(",
        "metal_record_mesh(", "returntarget.color", "record_render(", "record_reuse("}, isolated, 115);
  check(mt + "image.mm", {"metal_mesh_texture(commands.mesh_targets,image)"});
  check(mt + "frame.mm", {"commands_.has_passes"}, {"newBufferWithBytes:", "MeshSubmission::",
        "setDepthStencilState:", "drawIndexedPrimitives:"}, 320);
  std::ifstream input(root / (mt + "frame.mm"));
  const std::string frame(std::istreambuf_iterator<char>{input}, {});
  std::size_t pos = 0;
  for (auto call : {"metal_encode_offscreen_passes(", "metal_upload_images(", "command_buffer commit]",
                    "metal_publish_mesh_passes("}) {
    pos = frame.find(call, pos);
    if (pos == frame.npos) throw std::runtime_error(std::string("mesh submission order: ") + call);
  }
}

void probes() {
  check("tests/meshes/mcpp.toml", {"metal_mesh_reuse_test.cpp", "renderer-metal", "probe_options_test.cpp",
        "[target.'cfg(os=\"macos\")'.test]discover=[\"metal_mesh_pixel_test.mm\"]",
        "../support/offscreen_submission.cpp", "../support/offscreen_probe_window.cpp",
        "../support/offscreen_probe_options.cpp", "probe_options.cpp", "../support/frame_pool_macos.mm", "native_probe_loop_macos.mm",
        "image_marker_macos.mm", "win32_desktop_test_support.cpp"});
  check("tests/meshes/metal_mesh_reuse_test.cpp", {"metal_assign_mesh_targets(", "cases==24",
        "pending_and_failed(", "late->store(true)", "snapshot.expired()", "transposed"}, {"Metal/Metal.h"}, 130);
  check("tests/meshes/metal_mesh_pixel_test.mm", {"MetalPixelTestSurface", "MeshProgram::load(mesh_fixture::metal_package(vertex,fragment))",
        "[[vertex_id]]", "[[buffer(2)]]", "params.slots[3]", ".layout={40,24,4}", "MeshDepth::less",
        "MeshDepth::always", "MeshBlend::source_over", "request_pixel_capture()", "metal_pixel_near(",
        "#errorrejected", "ErrorCode::renderer_initialization_failed", "->rgba8!=previous",
        "pass->reuses()!=1", "pixels_match(**renderer,true)", "info.software_adapter"},
        {"slangc", "generated/", "metal_package()"}, 145);
  check("tests/meshes/probe_options.cpp", {"RendererBackend::metal", "metal_vertex()", "metal_fragment()"});
  check("tests/support/offscreen_probe_options.cpp", {"--wrong-target", "--allow-software", "--recovery",
        "RendererBackend::metal", "program_count", "options.wrong_target"}, {}, 50);
  check("tests/support/offscreen_probe_window.cpp", {"guard_probe_exit()", "with_frame_pool(", "same_device(",
        "system_of(", "surface==\"cocoa\"", "info.software_adapter"}, {}, 70);
  check("tests/meshes/native.cpp", {"native_probe::probe_options(", "native_probe::run_offscreen_probe(",
        "has_target(", "mark_texture", "DesktopTestAccess::try_exclusive",
        "if(!desktop.ready())return6;if(args->recovery)"});
  check("tests/support/offscreen_submission.cpp", {"with_frame_pool(", "wait_for_test_frame(", "Capture::reject_target",
        "ErrorCode::unsupported_platform", "ErrorCode::invalid_argument", "frame->reset()"}, {}, 65);
  check("tests/meshes/sequence.cpp", {"wrong_target(", "Capture::reject_target", "native_probe::same_device(",
        "retained->rgba8==previous.rgba8", "reuses()==16"});
  check("scripts/dev/offscreen_backends.py", {"'metal':('cocoa',)", "'dx12':('win32',)", "'x11','wayland'"},
        {"subprocess", "os.system("}, 15);
  check("scripts/dev/check_mesh_metal.py", {"verify(log,'metal',surface='cocoa',wrong_target=True)"},
        {"subprocess", "os.system("}, 35);
  check("scripts/dev/offscreen_evidence.py", {"defverify_events(", "allow_softwareornotwrong_target",
        "re.fullmatch(", "len(events)!=len(expected)+1", "generation=1", "MTLCommandBufferError"},
        {"subprocess", "os.system("}, 50);
  check("scripts/dev/mesh_evidence.py", {"defverify(", "verify_events(", "recovered=1", "reuses=64",
        "drained('empty',4)", "drained('closed',8)"}, {"subprocess", "os.system("}, 50);
  check("scripts/dev/offscreen_probe.py", {"defparse_options(", "defrun_native(", "MTL_DEBUG_LAYER", "--wrong-target",
        "timeout=60", "CGPUI_RENDERER", "ifresult.returncode:", "verify(result.stdout,args.backend,**policy)"},
        {"shell=True"}, 70);
  check("scripts/dev/check_mesh_probe.py", {"parse_options(", "run_native('S3'", "require_validation(log)"},
        {"subprocess", "os.system("}, 35);
  check("tests/ci/mesh_runner_fixture_test.py", {"test_vulkan_remains_default(", "test_native_arguments_and_policy(",
        "test_optional_wrong_target_and_software(", "test_status_and_timeout_precede_evidence(",
        "test_incompatible_options_never_launch("});
  check("tests/ci/mesh_validation_fixture_test.py", {"test_rejection_is_never_optional_in_a_wrong_target_run(",
        "test_software_requires_permission_and_matching_surface(", "test_diagnostics_override_a_complete_record("});
  check("tests/ci/mesh_metal_validation_fixture_test.py", {"test_complete_ordered_evidence(",
        "test_cocoa_hardware_only(", "test_wrong_target_retention_and_reuse(", "test_diagnostics_win_over_success("});
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/meshes"});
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
