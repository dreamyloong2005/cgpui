#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("scripts/dev/compare_progress_jit.py", 55,
        {"from preview_jit_probe import probe", "shutil.which('clang-repl')", "--count", "--backend"},
        {"--source", "--pid", "eval(", "exec(", "shell=True"});
  check("tests/ci/preview_jit_tool.py", 175,
        {"class JitTool:", "subprocess.Popen(", "close_fds=True", "worker.join(TIMEOUT)",
         "K32GetProcessMemoryInfo", "CGPUI_EXPECTED_JIT_FAILURE", "step not in (5, 50)", "process.kill()"},
        {"OpenProcess(", "LoadLibrary", "preview_client", "preview_session", "socket", "shell=True",
         "read_text(", "read_bytes(", "eval(", "exec("});
  check("tests/ci/preview_jit_steps.py", 105,
        {"child->set_layout(", "POLICIES", "'fine-adjust'", "client.call('reload'", "reply.fields['other']",
         "reply.fields['frame']", "launch_to_ready", "p50_ns", "p95_ns"},
        {"subprocess", "JitTool", "clang-repl", "ctypes"});
  check("tests/ci/preview_jit_probe.py", 145,
        {"source_workspace(directory)", "Supervisor('win32'", "run.rebuild(1)", "through_ready(",
         "tool.diagnostic()", "tool.update(", "tool.pid", "run.pid", "verify_step(", "physical='unverified'"},
        {"subprocess", "capture=True", "ctypes", "build.ninja", "os.system("});
  check("tests/ci/preview_jit_tool_fixture_test.py", 160,
        {"test_timeout_reaps_the_only_child", "test_real_diagnostics_recovery_and_retirement"});
  check("tests/ci/preview_jit_probe_fixture_test.py", 185,
        {"test_timing_and_sample_boundaries", "test_two_window_checks", "test_reject_wrong_tool_or_preview",
         "test_h4_ready_excludes_retirement", "test_reversed_order_has_no_h4_results"});
  for (const auto* path : {"examples/inspector/mcpp.toml", "examples/inspector/preview.cpp",
                           "scripts/dev/preview_session.py", "scripts/dev/preview_rebuild.py",
                           "scripts/dev/preview_client.py", "packages/app/mcpp.toml", "packages/ui/mcpp.toml"})
    check(path, 250, {}, {"preview_jit", "clang-repl", "JitTool", "LLVMOrc"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
