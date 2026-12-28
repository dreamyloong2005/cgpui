#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  const inspector_guard::Keys offline{"subprocess", "ctypes", "SendInput", "TestContext",
                                      "screen_capture", "ImageGrab", "os.system("};
  check("tests/physical_progress/mcpp.toml", 35,
        {"[targets.lab_progress_optical]", "main = \"native.cpp\"", "optical_session.cpp",
         "cgpui.component-lab", "discover = [\"optical_session_test.cpp\"]"}, {"cgpui.ui-testing"});
  check("tests/physical_progress/native.cpp", 45,
        {"valid_clock_id(", "scene.focus_slider_on_install()", "lab::run(", "native_probe::system_of(",
         "cx.renderer.backend_info()", "last_frame_statistics", "session.observe(", "session.finish("},
        {"dispatch_keystroke", "set_percent(", "test_context(", "SendInput", "request_capture", "Clock::now"});
  check("tests/physical_progress/optical_session.hpp", 40,
        {"class Session", "bool observe(", "bool finish("}, {"prelude.hpp", "return ", "windows.h"});
  check("tests/physical_progress/optical_session.cpp", 95,
        {"native_probe::same_device(", "device_generation", "software_adapter", "fallback_reason",
         "progress-optical-v1", "physical=unverified", "stats.present_count"},
        {"getenv(", "Clock::now", "dispatch_keystroke", "SendInput"});
  check("tests/physical_progress/optical_session_test.cpp", 120,
        {"transcript()", "hosts()", "unstable_frames()", "incomplete()"}, {"lab::run(", "Application::create"});
  check("scripts/dev/physical_progress_report.py", 55,
        {"from physical_progress.report import review", "--capture", "--native", "--require-50",
         "args.output.open('x'", "physical=unverified"}, offline);
  check("scripts/dev/physical_progress/report.py", 35,
        {"load_session(", "verify_file(capture", "verify_file(build", "read_trace(", "read_native(", "summarize(",
         "physical='unverified'", "level='T5-review'"}, offline);
  check("scripts/dev/physical_progress/native.py", 45,
        {"progress-optical-v1", "sha256(raw)", "scale_milli", "physical=unverified", "group['clock_id']"}, offline);
  check("scripts/dev/physical_progress/session.py", 120,
        {"physical_right_arrow", "high_speed_camera", "synchronized_sensor", "clock_id",
         "object_pairs_hook=_unique", "sample_px", "file_digest("}, offline);
  check("scripts/dev/physical_progress/trace.py", 80,
        {"from .edges import analyze", "tick <= last", "missing_trial", "wrong_value",
         "unverified_start", "digest.hexdigest()"}, offline);
  check("scripts/dev/physical_progress/edges.py", 85,
        {"def analyze(", "delta_ticks=green - press", "window_truncated", "color_reverted", "late_response"},
        {"import ", "open(", "sample_hz", "percentile"});
  check("scripts/dev/physical_progress/timing.py", 65,
        {"def summarize(", "len(valid) >= 50", "clock_error_ppm", "skew_us", "lower_us", "upper_us"},
        {"import ", "open(", "key_tick", "green_tick"});
  check("tests/ci/physical_progress_edges_fixture_test.py", 100,
        {"test_first_green_counts_not_its_confirmation", "test_full_window_failure_is_not_a_truncated_capture"});
  check("tests/ci/physical_progress_timing_fixture_test.py", 85,
        {"test_nearest_rank_only_after_fifty_observed", "test_outward_rounding_even_beyond_float_precision"});
  check("tests/ci/physical_progress_report_fixture_test.py", 175,
        {"test_review_is_not_physical_signoff_and_never_overwrites", "test_no_missing_or_changed_artifacts",
         "test_provenance_and_mapping", "test_no_tick_reuse_reordering_or_truncation",
         "test_native_session_and_scale_must_match", "test_native_limits_apply_even_when_the_panel_geometry_matches",
         "test_wrong_ui_value_is_not_masked_by_truncation"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
