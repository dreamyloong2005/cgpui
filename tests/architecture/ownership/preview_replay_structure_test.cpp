#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("examples/inspector/preview_commands.cpp", 115,
        {"record->last_event_dispatch", "EventKind::keyboard_key", "event.route.target_element_id",
         "event.result.consumed", "event.result.cancelled", "dispatch="},
        {"set_after_event_callback", "PlatformEvent", "key.text", "std::cout"});
  check("scripts/dev/preview_session.py", 135,
        {"--check-bar", "--retry-bar", "--check-slider", "--retry-slider", "--check-rollback", "--retry-rollback",
         "if not rollback and not args.allow_capture:", "if rollback and args.allow_capture:"},
        {"expected.png", "check_bar(", "client.targets", "json.loads("});
  check("scripts/dev/preview_replay.py", 60,
        {"Child([exe]", "client = Client(", "child.finish()", "write_view(", "preview_rollback_case.exercise, False",
         "capture=capture", "'state-only'"},
        {"subprocess", "json.loads", "eval(", "pickle", "os.environ", ".pixels", ".targets", "client.call("});
  check("scripts/dev/preview_retry.py", 115,
        {"resolve(strict=True)", "read(LIMIT + 1)", "object_pairs_hook", "_check_group(", "old['retry_of']",
         "preview_slider_case.recipe", "args.retry_slider", "preview_rollback_case.recipe", "args.retry_rollback",
         "check_history(old, FAILURES)", "check_pixels("},
        {"subprocess", "eval(", "pickle", "Client(", "Child(", "os.environ", ".png", "write_"});
  check("scripts/dev/preview_case.py", 115,
        {"class ProgressCase", "client.call(", "frames[w]", "dispatch", "different-group", "self.frames.update(updated)"},
        {"json.loads", "eval(", "pickle", "Child(", "os.environ", "time.sleep(", "subprocess", ".targets", ".pixels"});
  const auto isolated = {"json.loads", "eval(", "pickle", "Child(", "os.environ", "time.sleep(", "subprocess",
                         ".targets", ".pixels", "client.call("};
  check("scripts/dev/preview_bar_case.py", 50,
        {"def recipe(", "def exercise(", "ProgressCase(", "case.start()", "check_bar(", "case.finish()"}, isolated);
  check("scripts/dev/preview_slider_case.py", 65,
        {"def recipe(", "def exercise(", "valid_history(", "ProgressCase(", "case.start()", "case.reload(SWAP", "case.reload(SINGLE",
         "case.observe('capture', 'b', 25", "check_slider(", "case.finish()"}, isolated);
  check("scripts/dev/preview_rollback_case.py", 65,
        {"def recipe(", "def exercise(", "case.start()", "case.reload(FINE,", "repeat=True",
         "expected_status='rejected'", "case.reload(RESET,", "expected_percent=expected", "case.finish()"}, isolated);
  const auto history = {"Client(", "Child(", "eval(", "json.loads(", "open(", "read_bytes(", "client.call(",
                        "write_", "subprocess", "os.environ", "exercise(", "pickle", ".png"};
  check("scripts/dev/preview_pixel_history.py", 40,
        {"check_pixels(", "preview_slider_case.valid_history(", "pixel-mismatch", "mismatched"}, history);
  check("scripts/dev/preview_rollback_history.py", 80,
        {"check_history(", "state-only", "'comparison' in row", "step-mismatch", "frames[window]",
         "check_pair(", "check_tree(", "dispatch(", "reason != (failure", "INTERRUPTIONS"}, history);
  check("scripts/dev/preview_rollback_evidence.py", 80,
        {"def check_pair(", "def check_tree(", "def dispatch(", "COLOR_COLUMN", "NARROW_SLIDER",
         "DEFAULT_SLIDER", "step-mismatch", "missing-diagnostic", "wrong-revision", "stale-frame"}, history);
  const auto pixels = {"client.call(", "import os", "subprocess", "read_bytes(", "write_bytes(", "open(", "json.loads("};
  check("scripts/dev/preview_slider.py", 70,
        {"slider_region(", "check_slider(", "validate_frame(", "demo/slider:slider", "rgba(", "compare_region("}, pixels);
  check("scripts/dev/preview_bar.py", 60,
        {"bar_region(", "check_bar(", "validate_frame(", "EDGE_PX", "compare_region("}, pixels);
  check("scripts/dev/preview_region.py", 65,
        {"compare_region(", "EDGE_PX = 1", "TOLERANCE = 2", "if mismatched:", "export(", "strict=True"}, pixels);
  check("scripts/dev/preview_replay_view.py", 85,
        {"default-src 'none'", "escape(", "index.html", "open('x'"},
        {"<script", "javascript:", "https:", "http:", "read_text(", "read_bytes(", "client.call(", "subprocess"});
  check("tests/ci/preview_replay_fixture_test.py", 165, {"preview_session.main(", "stale-frame", "pixel-mismatch"});
  check("tests/ci/preview_retry_fixture_test.py", 100, {"different-group", "assert_not_called()", "retry_of"});
  check("tests/ci/preview_bar_fixture_test.py", 125, {"assertRaises(", "check_bar(", "decompress("});
  check("tests/ci/preview_replay_probe.py", 90,
        {"--allow-capture", "manifest(first)", "--retry-bar", "--retry-slider", "report_sha256"});
  check("tests/ci/preview_slider_replay_probe.py", 85,
        {"check_slider(", "number_bounds", "demo/value:slider,demo/slider:number", "demo/slider:slider", "b_image"});
  check("tests/ci/preview_slider_fixture_test.py", 135, {"check_slider(", "assertRaises(", "decompress("});
  check("tests/ci/preview_slider_replay_fixture_test.py", 170,
        {"--check-slider", "--retry-slider", "stale-frame", "invalid-receipt", "assert_not_called()"});
  check("tests/ci/preview_rollback_fixture_test.py", 175,
        {"--check-rollback", "--retry-rollback", "unexpected-acceptance", "step-mismatch", "assert_not_called()"});
  check("tests/ci/preview_rollback_history_fixture_test.py", 110,
        {"--retry-rollback", "assert_not_called()", "missing-diagnostic", "TimeoutError", "step-mismatch"});
  check("tests/devtools/mcpp.toml", 60, {"preview_rollback_test.cpp"});
  check("tests/devtools/preview_rollback_test.cpp", 140,
        {"PreviewHost", "TestApp", "host.poll()", "rejected revision=6 line=1 column=116", "verify(5)",
         "verify(50)", "id == 22", "run(2)", "device", "denied"}, {"Application::create(", "request_capture("});
  check("tests/ci/preview_rollback_probe.py", 110,
        {"def check(data, expected_code)", "step-mismatch", "expected_percent", "--check-rollback",
         "--retry-rollback", "manifest(first)", "check_trio(", "check_identity(", "check_control("},
        {"--allow-capture", "shell=True", "preview_rollback_history", "preview_rollback_case"});
  check("tests/ci/preview_rollback_audit.py", 90,
        {"PATCH_DIGEST", "check_control(", "check_identity(", "check_trio(", "same_build", "report_sha256"},
        {"preview_rollback_case", "preview_rollback_history", "preview_rollback_evidence", "subprocess"});
  check("tests/ci/preview_rollback_probe_fixture_test.py", 100, {"probe.check(", "probe.run(", "same_build"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
