#include "scene_structure.hpp"

namespace {
void effect_probe() {
  using namespace scene_guard;
  check("tests/renderer/mcpp.toml", {"[targets.lab_effect_target_probe]kind=\"bin\"main=\"effect_target_probe.cpp\"",
        "effect_target_sequence.cpp", "effect_target_pool.mm"});
  std::ifstream input(root / "tests/renderer/mcpp.toml");
  const std::string manifest(std::istreambuf_iterator<char>{input}, {});
  const auto discovery = manifest.find("\n[test]");
  if (discovery == manifest.npos || manifest.find("effect_target_", discovery) != manifest.npos)
    throw std::runtime_error("native effect target probe must not run in test discovery");
  check("tests/renderer/effect_target_probe.cpp", {"EffectProgram::max_package_bytes", "EffectProgram::load(",
        "targets(*good)!=requested", "targets(*wrong).contains(requested)", "create_dx12_renderer",
        "create_vulkan_renderer", "returncreate_renderer;", "DesktopTestAccess::try_exclusive",
        "native_probe::system_of(", "actual!=requested", "info.software_adapter||!info.fallback_reason.empty()",
        "verify_effect_targets("}, {"--allow-software", "slangc", "effect_fixture.hpp", "src/renderer/"}, 105);
  check("tests/renderer/effect_target_sequence.hpp", {"boolverify_effect_targets(", "boolwith_effect_frame_pool("},
        {"wait_for_test_frame(", "prepare_effect(", "request_pixel_capture("}, 30);
  check("tests/renderer/effect_target_pool.mm", {"@autoreleasepool", "returnrun();"}, {}, 20);
  check("tests/renderer/effect_target_sequence.cpp", {"renderer.prepare_effect(wrong)", "renderer.prepare_effect(good)",
        "ErrorCode::unsupported_platform", "wait_for_test_frame(", "request_pixel_capture(", ".clip_rect=Rect{}",
        "->draw_effect(draw)", "->present()", "Step::progress,Step::clipped,Step::progress,Step::visible,Step::progress",
        "same_device(", "pixels->rgba8==previous.rgba8", "check.match(", "submitted_draws.effect_count!=1",
        "with_effect_frame_pool(submit)"}, {"--allow-software", "src/renderer/", "create_renderer("}, 115);
}
} // namespace

int main() try {
  using namespace scene_guard;
  effect_probe();
  const Tokens offline{"slangc", "subprocess", "os.system(", "ctypes", "shell=True"};
  check("scripts/ci/offscreen_packages.py", {"defread_payloads(", "defchecked_program(",
        "read_envelope(stream,limit)", "offset<=len(data)<=limit", "checksum(stages[name])", "targetnotin(1,2,3)", "version==2",
        "'.cgeffect':b'CGEF'", "names=metaliftarget==3else", "check_metal_stage(stage,name,package,group,magic)",
        "METAL_COMPUTEifmagic==b'CGCP'elseMETAL_GRAPHICS"}, offline, 80);
  check("scripts/ci/offscreen_reader.py", {"defread_envelope(stream,limit)", "remaining=limit+1", "size=4096",
        "size=64*1024", "requested=min(size,remaining)", "stream.read(requested)", "remaining-=len(block)"},
        {"stream.read()", "stream.read(limit", "read_bytes(", "subprocess", "os.system("}, 35);
  check("tests/ci/metal_envelope_fixture_test.py", {"MeasuredStream(", "read_payloads(", "checked_program(",
        "stream.tell(),limit+1", "max(stream.requests),4096"}, offline, 100);
  check("scripts/ci/offscreen_metal.py", {"stage.decode('utf-8')", "metal_stdlib", "text.partition(",
        "('msl_vs','msl_ps')", "('msl_cs',*METAL_GRAPHICS)", "compute_main_{group}", "[[kernel]]"}, offline, 40);
  check("scripts/dev/trim_shader_package.py", {"checked_program(", "TemporaryDirectory(",
        "magicnotin(b'CGMP',b'CGCP',b'CGGM')", "os.rename(", "os.link(", "source_sha256=", "target_sha256=",
        "pack('<I',2)"}, offline, 90);
  check("scripts/ci/resource_tools/shaders.py", {"FORMATS", "checked_program(", "sha256(data)", "requirednotinstages",
        "'metal':'msl_vs'"},
        {"open(", "read_bytes(", "subprocess", "trim_shader_package"}, 45);
  check("scripts/ci/resource_tools/manifest.py", {"reader=shader_reader(row,backend)"},
        {"DXBC", "SPIR-V", "trim_shader_package", "CGGM"});
  check("scripts/ci/check_offscreen_consumers.py", {"'vk_vs'notinshaders", "external_payloads("}, offline, 100);
  check("tests/ci/trim_shader_package_fixture_test.py", {"test_v2_exact_records_and_report(",
        "test_short_write_and_late_competing_writer(", "test_reject_dual_effect_even_with_matching_extension("});
  check("tests/ci/offscreen_target_fixture_test.py", {"test_v1_and_v2_stage_identity(",
        "test_linux_requires_vulkan_in_every_package("});
  check("tests/ci/resource_shader_fixture_test.py", {"test_actual_backend_even_for_any_and_inventory(",
        "test_missing_optional_and_pin_semantics(", "test_metal_graphics_only_for_v2_effects_and_meshes(",
        "test_metal_compute_group_and_stages(",
        "test_effect_outer_containers_checked_before_target_selection("});
  check("scripts/ci/shader_stage_trial.py", {"read_input(path,target,trimmed)", "owners.setdefault((key,payload),number)",
        "archive(programs,trial=True,reuse=True)", "saved_zip_bytes=original-trial",
        "choices=('dual','dx12','vulkan','metal')"}, offline, 95);
  check("scripts/ci/shader_trial_inputs.py", {"checked_program(stream,path,magic)", "read_envelope(stream,MAX_RECEIPT)",
        "MAX_RECEIPT=64*1024", "len(raw)>MAX_RECEIPT",
        "object_pairs_hook=_unique", "group!=actual_group", "key=(magic,version,slot,compiler,options,wrapper,group)",
        "metal_options(meta,stages,group)", "compute_main_{group}"}, offline, 130);
  check("scripts/ci/shader_trial_metal.py", {"tuple(stages)!=slots", "meta['target_id']!=3",
        "-DCGPUI_COMPUTE_STAGE={index}", "-DCGPUI_GROUP_SIZE={group}", "-DCGPUI_MESH_VERTEX=",
        "meta.get('flags')!={'metal':flags}"}, offline, 40);
  check("scripts/ci/shader_trial_zip.py", {"BytesIO()", "owner>=number", "compresslevel=9", "restore(body,i,shared)",
        "restored!=program[1]"}, {"extractall(", "subprocess", "write_bytes(", "write_text("}, 95);
  check("tests/ci/shader_stage_trial_fixture_test.py", {"test_dual_trial(", "test_contract_boundaries(",
        "test_target_selection_and_tamper(", "test_receipt_drift(", "test_input_errors("}, {}, 210);
  check("tests/ci/shader_trial_metal_fixture_test.py", {"test_direct_seven_packages(", "test_contract_boundaries(",
        "test_receipt_drift(", "test_direct_only("}, offline, 145);
  check("tests/ci/shader_trial_zip_fixture_test.py", {"test_restore_without_originals(",
        "test_bad_reference(", "test_unequal_roundtrip_fails("});

  const std::string base = "src/renderer/";
  check(base + "shader_package.cpp", {"version!=1&&version!=2", "stages.size()!=3*count",
        "target!=1&&target!=2&&target!=3",
        "end=2*count", "word(package,0)!=i+1"},
        {"_WIN32", "__linux__", "VkDevice", "ID3D12Device"}, 85);
  check("include/cgpui/renderer/effect_program.hpp", {"string_viewmetal_vertex()const;", "string_viewmetal_fragment()const;"},
        {"Metal/Metal", "shader_stages_internal", "utf8.hpp"}, 50);
  check(base + "shader_stages.cpp", {"boolmetal_stage(", "utf8::valid(text)", "[[vertex]]", "[[fragment]]",
        "vertex_main(", "fragment_main("}, {"Metal/Metal", "slangc"}, 110);
  check(base + "effect_program.cpp", {"detail::dxil_stage(", "detail::spirv_stage(",
        "detail::metal_stage(p.metal_vertex()", "detail::metal_stage(p.metal_fragment()", "valid_stages(*program)"},
        {"_WIN32", "__APPLE__", "Metal/Metal", "slangc"}, 45);
  check(base + "dx12/dx12_effect.cpp", {"dxil_vertex().empty()", "ErrorCode::unsupported_platform",
        "require_dxil(program)", "require_dxil(effect.program)"});
  check(base + "vulkan/vulkan_custom_effects.cpp", {"spirv_vertex().empty()", "ErrorCode::unsupported_platform",
        "require_spirv(program)", "require_spirv(effect.program)"});
  check("tests/renderer-neutral/mcpp.toml", {"effect_target_test.cpp"});
  check("tests/renderer-neutral/effect_target_test.cpp", {"check_target(target)", "package(target,true)",
        "metal_fragment().starts_with(ps)", "std::span{bytes}.first(i)"}, {"create_renderer("}, 135);
  check(base + "dx12/dx12_compute_frame.cpp", {"dxil_compute().empty()", "ErrorCode::unsupported_platform"});
  check(base + "dx12/dx12_mesh_frame.cpp", {"dxil_vertex().empty()", "ErrorCode::unsupported_platform"});
  check(base + "vulkan/vulkan_compute_frame.cpp", {"spirv_compute().empty()", "ErrorCode::unsupported_platform"});
  check(base + "vulkan/vulkan_mesh_frame.cpp", {"spirv_vertex().empty()", "ErrorCode::unsupported_platform"});
  check("tests/render_graph/mcpp.toml", {"graph_target_test.cpp", "target_rejection.cpp"});
  check("tests/render_graph/graph_target_test.cpp", {"targeted(", "RenderGraph::load_mesh", "actual.empty()",
        "std::rotate(", "dx_group", "vk_group"}, {"create_renderer("}, 140);
  check("tests/render_graph/native.cpp", {"--reject-target", "reject_target("});
  check("tests/render_graph/target_rejection.cpp", {"ErrorCode::unsupported_platform", "invalidate_image(",
        ".clip_rect=Rect{}", "check.match(", "dispatches()"}, {}, 95);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
