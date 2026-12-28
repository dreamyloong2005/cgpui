#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("scripts/dev/measure_preview_reload.py", 55,
        {"from preview_reload_probe import probe", "allow_abbrev=False", "--count", "--gap-us",
         "--allow-software", "--fail-on-tail", "slow_ids", "--thread-cpu", "--layout", "--upper-edge"},
        {"--source", "--pid", "--command", "subprocess.run", "shell=True", "eval(", "exec("});
  check("tests/ci/preview_reload_probe.py", 130,
        {"source_workspace(directory)", "build_preview(work,", "tests/support/preview_reload_trace.hpp",
         "reload_trace::begin()", "reload_trace::frame(", "reload_trace::polled(", "reload_trace::save()",
         "Child([binary, '--rebuild']", "child.finish()", "time.perf_counter_ns()", "verify_step(run, step)",
         "level='T2'", "input='injected'", "physical='unverified'", "placement.require_desktop(before)",
         "placement.require_desktop(after)", "placement.correlate(", "one.SingleClient", "one.exercise"},
        {"capture=True", "subprocess", "build.ninja", "ctypes", "os.system(", "reply.pixels", "JitTool"});
  check("tests/ci/preview_reload_trace.py", 105,
        {"class Request:", "len(lines) > 4096", "sum(stages) != total", "call.number != number",
         "outside_host_ns=call.elapsed - host", "TAIL_NS = 400_000_000", "slow_stages", "extra_frame_requests",
         "frames.pop('b')", "submit_cpu_ns", "submit_bracket_ns", "ns <= cpu[0]"},
        {"subprocess", "Child(", "Client(", "perf_counter", "read_text(", "write_text(", "open("});
  const auto trace = check("tests/support/preview_reload_trace.hpp", 120,
        {"std::chrono::steady_clock", "std::array<Request, 4096>", "inline void begin() noexcept",
         "inline void frame(", "inline void polled(bool ready) noexcept", "inline bool save() noexcept",
         "record->renderer->last_frame_diagnostic_snapshot()", "std::ios::noreplace", "\"reload.trace\""},
        {"std::cout", "std::cerr", "std::vector", "std::string", "getenv(", "request_pixel_capture(",
         "last_frame_pixels(", "pipes.", "CG1 1 ", "std::thread"});
  auto cursor = trace.find("inline bool save()");
  for (const auto* field : {"std::ofstream", "row.id", "row.polls", "row.first_poll_ns", "row.host_ns",
                            "window.count", "window.callback_ns", "t.total_nanoseconds", "t.pacing_wait_nanoseconds",
                            "t.resource_preparation_nanoseconds", "t.image_acquisition_nanoseconds",
                            "t.command_recording_nanoseconds", "t.queue_submission_nanoseconds", "t.presentation_nanoseconds"}) {
    cursor = trace.find(field, cursor);
    if (cursor == std::string::npos) throw std::runtime_error("Unexpected reload trace column order");
  }
  check("tests/ci/preview_reload_fixture_test.py", 190,
        {"test_relative_durations_and_frame_order", "test_reject_broken_or_uncorrelated_traces",
         "test_tail_thresholds_are_per_request_not_summed", "test_isolated_entry_and_software_opt_in",
         "test_cli_bounds_and_opt_in_tail_exit"});
  check("tests/ci/preview_submit_probe.py", 85,
        {"SITES", "state.queue->ExecuteCommandLists(1, lists)", "return vkQueueSubmit(", "len(selected) != 1",
         "lines.remove(selected[0])", "app / 'submit.cpp'", "submit_trace::Scope"},
        {"subprocess", "build.ninja", "ctypes", "os.system(", "shutil.rmtree(", ".unlink("});
  check("tests/support/preview_submit_trace.hpp", 48,
        {"thread_local", "steady_clock", "std::exchange(calls, 0)", "CpuBracket", "bracket.finish("},
        {"ofstream", "vector", "cgpui/", "printf", "cout", "cerr", "GetThreadTimes(", "clock_gettime("});
  check("tests/support/preview_submit_cpu.hpp", 60,
        {"GetThreadTimes(GetCurrentThread()", "CLOCK_THREAD_CPUTIME_ID", "end < start", "cpu = end - start"},
        {"OpenProcess(", "OpenThread(", "GetProcessTimes(", "ofstream", "vector", "cgpui/"});
  check("tests/support/preview_window_layout.hpp", 20, {"class Occluder;", "bool matches(", "bool place("},
        {"windows.h", "HWND", "inline ", "SetWindowPos"});
  check("tests/support/preview_window_layout.cpp", 175,
        {"GetWindowThreadProcessId", "GetCurrentThreadId()", "GetCurrentProcessId()", "SWP_NOACTIVATE",
         "SWP_NOOWNERZORDER", "WindowFromPoint", "GW_HWNDPREV", "DWMWA_CLOAKED", "GetDpiForWindow",
         "EqualRect(&p.a.client, &p.b.client)", "runtime.app_opened_windows()", "detail::exposed(p.b)",
         "EqualRect(&p.a.outer, &p.b.outer)", "mask->open(p.a.outer)", "p.mask->intact()",
         "detail::exposed(p.front)", "detail::exposed(p.a, p.b.hwnd, p.front.hwnd)", "++occluder_checks"},
        {"SetForegroundWindow(", "FindWindow", "EnumWindows", "SendMessage", "GetWindowText", "GetPixel",
         "BitBlt", "SetCursorPos", "SendInput", "ShowWindow", "ofstream"});
  check("tests/support/preview_occluder.hpp", 45, {"class Occluder final", "~Occluder();", "bool intact()"},
        {"CreateWindow", "DestroyWindow", "inline "});
  check("tests/support/preview_occluder.cpp", 100,
        {"WS_EX_NOACTIVATE", "MA_NOACTIVATEANDEAT", "WS_EX_TOOLWINDOW", "WM_NCCREATE", "GWLP_USERDATA",
         "BLACK_BRUSH", "UpdateWindow(", "GetCurrentThreadId()", "UnregisterClassW", "DestroyWindow(own)"},
        {"SendInput", "SetForegroundWindow", "SetFocus(", "PostQuitMessage", "BitBlt", "GetPixel", "cgpui/"});
  check("tests/support/preview_layout_checks.hpp", 20, {"bool before();", "bool after(", "bool save();"},
        {"inline ", "ofstream", "std::array"});
  check("tests/support/preview_layout_checks.cpp", 75,
        {"std::array<Checks, 4096>", "preview_layout::matches(rows[used].occluder_checks)",
         "preview_layout::place(", "std::ios::noreplace", "rows[i].occluder_checks"},
        {"std::vector", "std::string", "pipes.", "getenv("});
  check("tests/ci/preview_layout_probe.py", 95,
        {"Win32DesktopTestLease", "layout_checks::before()", "layout_checks::after(", "sum(checks) > row['outside_host_ns']",
         "snapshot.get('remote')", "snapshot.get('session')", "occluder.close(); pipes.close();",
         "abort_trial()", "row['occluder_checks']", "preview_occluder"},
        {"subprocess", "ctypes", "os.system(", "build.ninja"});
  check("tests/ci/preview_single_probe.py", 110,
        {"SingleClient(TimedClient)", "window_identity(", "data['a'] != data['b']", "scene.set_percent(50)",
         "frame.window_runtime_id != b", "reload_trace::reject()", "reply.fields['frame'] != reply.fields['other']"},
        {"subprocess", "ctypes", "capture=True", "write_text(", "target=("});
  check("tests/ci/preview_single_fixture_test.py", 140,
        {"test_matching_workload_and_gap", "test_identical_root_is_required_only_for_single"});
  check("tests/ci/preview_control_fixture_test.py", 145,
        {"test_no_fictitious_second_frame", "test_submit_cpu_bracket_and_coarse_clock",
         "test_layout_checks_exclude_handshake_and_host_time", "test_cli_refuses_unavailable_combinations"});
  check("scripts/dev/compare_preview_reload.py", 135,
        {"def workload(", "def frame_check(", "require_desktop(", "cpu_over_bracket", "set(LAYOUTS)",
         "evidence.same(groups, report['summary']", "evidence.read(path)", "integer(snapshot['ac_line'])",
         "TAIL_NS", "'edge' in r", "integer(row['occluder_checks'])"},
        {"subprocess", "ctypes", "Child(", "build_preview(", "write_text(", "eval(", "exec("});
  check("tests/ci/preview_comparison_fixture_test.py", 110,
        {"test_require_matched_trials", "test_reject_mutated_samples_and_summary", "test_emit_all_slow_ids_before_exit"});
  check("tests/ci/preview_occlusion_fixture_test.py", 100,
        {"test_occlusion_is_not_a_third_render_target", "test_complete_sets_and_matching_workloads",
         "test_require_same_protocol_for_every_request", "test_cli_outputs_all_layouts_at_strict_tail_boundary"});
  check("tests/ci/preview_submit_fixture_test.py", 110,
        {"test_primary_dx12_only_not_verifier_tail", "test_vulkan_only_not_keyed_mutex", "native_submit=True"});
  for (const auto* path : {"src/renderer/dx12/dx12_frame_submission.cpp",
                           "src/renderer/vulkan/vulkan_frame_submission.cpp"})
    check(path, 80, {}, {"submit_trace::", "preview_submit_trace", "CGPUI_PREVIEW_SUBMIT_TRACE",
                         "CGPUI_PREVIEW_THREAD_CPU", "preview_submit_cpu", "GetThreadTimes("});
  // No protocol or runtime instrumentation in the real application.
  for (const auto* path : {"examples/inspector/mcpp.toml", "examples/inspector/preview.cpp",
                           "examples/inspector/preview_host.cpp", "examples/inspector/preview_commands.cpp",
                           "scripts/dev/preview_session.py", "scripts/dev/preview_client.py",
                           "packages/app/mcpp.toml", "packages/ui/mcpp.toml"})
    check(path, 250, {}, {"preview_reload_trace", "reload_trace::", "reload.trace", "measure_preview_reload",
                          "preview_window_layout", "preview_occluder", "layout_checks::", "SingleClient",
                          "CGPUI_PREVIEW_THREAD_CPU"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
