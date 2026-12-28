#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("tests/devtools/mcpp.toml", 60, {"shader_rejection.cpp", "shader_rejection_test.cpp",
        "shader_arguments.cpp", "shader_arguments_test.cpp", "../support/win32_desktop_test_support.cpp"});
  check("tests/devtools/shader_arguments.hpp", 25,
        {"enum class ShaderHost", "enum class ShaderMode", "shader_arguments(", "shader_host()"},
        {"windows.h", "TargetConditionals", "return "});
  check("tests/devtools/shader_arguments.cpp", 55,
        {"--watch-effect", "--measure", "--reject-target", "ShaderHost::windows", "ShaderHost::linux_desktop",
         "ShaderHost::macos", "std::nullopt"}, {"getenv(", "Application::", "filesystem"});
  check("tests/devtools/shader_arguments_test.cpp", 70,
        {"host_modes()", "invalid_arguments()", "--reject-target", "shader_arguments(6, argv, windows)"});
  check("tests/devtools/shader_rejection.hpp", 20, {"expected_rejection(", "rejected_reload("},
        {"prelude.hpp", "session.hpp", "timeline.hpp", "return "});
  check("tests/devtools/shader_rejection.cpp", 50,
        {"missing_target(", "reload.attempted == 4", "reload.active == 3", "root != other",
         "color.slang: ", "line == 1 && column == 36",
         "Rectangle effect has no DXIL target", "Rectangle effect has no SPIR-V target",
         "Rectangle effect package has no Metal target"}, {"Renderer::", "Session::", "getenv("});
  check("tests/devtools/shader_rejection_test.cpp", 80,
        {"target_errors()", "coordinates_and_reload()", "Commit::stale", "RendererBackend::unknown"});
  check("tests/devtools/native_shader.cpp", 200,
        {"shader_arguments(argc, argv)", "ShaderMode::reject_target", "expected_rejection(", "live->effect() != program",
         "Window(cx.runtime, session.other).active()", "rejection revision=4 active=3 reason=missing-target"},
        {"Rectangle effect has no", "std::system(", "slangc"});
  check("tests/devtools/shader_timeline.hpp", 65, {"rejected_reload(reject_target, *reload)"});
  check("tests/ci/live_effect_edits.py", 45,
        {"def edit(", "def prepare(", "def theme(", "return c + ;", "color.slang", "progress.live.json",
         "def check_edit(", "current != pending", "theme(8 if step == 4 else 20)", "prior['dependencies']"},
        {"subprocess", "EffectWatch", "compile_stage("});
  check("tests/ci/live_effect_syntax.py", 95,
        {"class SyntaxRejection", "watch.failed_compile_exit", "LIVE.unpack_from(", "package_evidence(",
         "receipt_sha256", "check_rollback(", "syntax.json", "BROKEN.index(", "def measured_program(",
         "def verify_save(", "expected_config=theme(20)", "actual != dict(expected, revision=watch.revision)",
         "check_edit(watch.pending,"},
        {"subprocess", "publish(", "compile_stage(", "write_bytes("});
  check("scripts/dev/watch_effect.py", 155, {"isinstance(exc, CompilationFailure)", "failed_compile_exit"},
        {"SyntaxRejection", "color.slang", "syntax.json"});
  check("tests/ci/live_effect_rejection.py", 55,
        {"package_evidence(folder, self.other, expected_config=theme(8))", "next_watch.revision = watch.revision",
         "candidate['revision'] != 4", "candidate['dependencies'] != self.prior['dependencies']",
         "check_edit(watch.pending,", "package != self.evidence", "rejection.json"},
        {"publish(", "subprocess", "compile_stage("});
  check("tests/ci/live_effect_package.py", 150,
        {"checked_program(stream, path, b'CGEF')", "inputs(source, folder / 'progress.live.json')",
         "LIVE.pack(", "capabilities.check_dxil(", "capabilities.check_spirv(", "effect_metal.source_bytes(",
         "receipt_sha256", "current.config != expected_config"},
        {"subprocess", "compile_stage(", "build_snapshot(", "write_bytes("});
  check("tests/ci/live_effect_comparison.py", 110,
        {"save_sample(", "audit(steps,", "device['software']", "times[24], times[47]", "self.stages.setdefault(",
         "self.packages.setdefault(", "rejection.json", "syntax.json", "check_rollback(",
         "row['package_sha256']", "measured_program(revision, prior, recovered)",
         "rejected['dependencies'] != self.preserved[target]['dependencies']"},
        {"subprocess", "EffectWatch", "compile_stage("});
  check("tests/ci/live_effect_matrix.py", 90,
        {"def cases(", "digest(probe) != identity", "Comparison()", "package_evidence(folder, target)",
         "comparison.record(", "physical='unverified'", "matrix.json"},
        {"Popen(", "subprocess.run(", "shell=True", "exist_ok=True", "allow-software"});
  check("tests/ci/live_effect_package_fixture_test.py", 195,
        {"test_config_reuse_and_error_preserving_last_package(", "test_stale_receipt_and_json_type_drift(",
         "test_wrong_stage_and_bindings_even_with_matching_receipt("});
  check("tests/ci/live_effect_rejection_fixture_test.py", 180,
        {"test_only_r4_is_the_other_target(", "test_exactly_one_ack_between_steps_three_and_four(",
         "test_ack_requires_a_successful_r4_publication(", "test_invalid_modes_fail_before_launch(",
         "test_wrong_diagnostic_is_not_a_syntax_rollback(", "test_wrong_target_requires_the_whole_edit("});
  check("tests/ci/live_effect_syntax_fixture_test.py", 100,
        {"test_r4_records_abnormal_exit_separately_and_resets_on_recovery(", "test_error_origin_message_and_coordinates(",
         "test_broken_publication_and_retained_files_must_agree(", "test_rejection_needs_the_attempted_spacing_edit("});
  check("tests/ci/live_effect_matrix_fixture_test.py", 195,
        {"test_native_matrix(", "test_fail_fast_and_no_reuse(", "test_completed_matrix_is_never_overwritten(",
         "test_identity_program_rejection_and_timing_faults(", "'program', 'no-program'", "'r4-other'"});
  check("tests/ci/live_effect_saves_fixture_test.py", 100,
        {"test_matching_red_and_repaired_publications(", "test_stale_program_with_a_matching_receipt(",
         "test_config_drift_even_when_live_and_disk_agree(", "test_live_receipt_revision_and_baselines("},
        {"subprocess", "probe.run(", "time.sleep("});
  check("tests/ci/live_effect_tools_fixture_test.py", 95,
        {"CGPUI_TEST_EFFECT_TOOLS", "test_actual_live_stages_and_recovery(", "check.program(recovered,",
         "LIVE.unpack_from(live)", "test_other_target_publication(", "syntax.advance(watch, folder, 4)",
         "syntax.verify_save(watch, folder)", "switch.other, expected_config=theme(8)"},
        {"subprocess", "step 4", "rejection revision="});
  check("tests/ci/live_effect_process.py", 40,
        {"tool_deadline.set(", "tool_deadline.reset(token)", "remaining(deadline)", "child.kill()", "child.wait(timeout=5)"},
        {"Popen(", "shell=True", "taskkill"});
  check("tests/ci/live_effect_probe.py", 145,
        {"with compilation(min(deadline,", "stop_child(child)", "SyntaxRejection()", "rejection.advance(",
         "child.wait(timeout=remaining(", "events.get(timeout=remaining(",
         "sample['package_sha256'] = rejection.verify_save(watch, folder)"},
        {"child.wait()", "def edit(", "def prepare(", "LIVE.unpack_from(", "package_evidence("});
  check("tests/ci/live_effect_deadline_fixture_test.py", 135,
        {"test_one_shared_deadline_for_version_compile_and_validation(", "test_slow_poll_cannot_return_success_after_budget(",
         "test_slang_version_requires_success_and_nonempty_output(", "test_native_exit_and_report_share_the_original_deadline(",
         "test_compile_timeout_cannot_become_expected_rejection(", "test_expired_before_launch_and_stubborn_child("});
  check("tests/ci/live_effect_lease_fixture_test.py", 100,
        {"test_probe_matrices_in_one_lease(", "test_exact_busy_exit_and_stderr(", "test_unsupported_options_never_launch("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
