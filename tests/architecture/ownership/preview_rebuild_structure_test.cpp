#include "inspector_structure.hpp"

namespace {
using inspector_guard::check;

void restore() {
  const auto pure = {"cgpui/", "preview_host.hpp", "pipes.hpp", "WindowRuntime", "ElementId",
                     "getenv(", "filesystem", "iostream", "fstream", "windows.h", "reinterpret_cast"};
  check("examples/inspector/preview_restore.hpp", 40,
        {"struct ProgressSeed", "struct PreviewSeed", "parse_preview_seed(", "parse_preview_start("}, pure);
  check("examples/inspector/preview_restore.cpp", 100,
        {"preview_restore.hpp", "parse_preview_seed(", "parse_preview_start(", "windows restore ",
         "demo/slider", "\"v1\"", "\"v2\""}, pure);
  check("examples/inspector/mcpp.toml", 40, {"preview_restore.cpp", "preview_first_present.cpp", "preview_handoff.cpp"});
  const auto bootstrap = check("examples/inspector/preview.cpp", 65,
        {"--rebuild", "--restore", "pause_input(restore)", "parse_preview_start(*first)", "Application::create()", "focus_slider_on_install()",
         "host->expect_first(", "host->observe_first("},
        {"parse_preview_seed(", "progress_percent(", "observer_.latest(", "demo/slider"});
  if (bootstrap.find("parse_preview_start(*first)") > bootstrap.find("Application::create()"))
    throw std::runtime_error("Reject invalid restore payloads before opening native windows");
  check("examples/inspector/preview_first_present.cpp", 65,
        {"PreviewHost::observe_first(", "present_sequence", "progress_percent(", "progress_controls(",
         "PreviewHost::restored()", "first_a_", "first_b_"},
        {"parse_preview_seed(", "pipes.hpp", "request_capture(", "test_context(", "dispatch_keystroke("});
  check("examples/inspector/preview_handoff.hpp", 35, {"struct PreviewHandoff", "struct Mark", "PreviewSeed"}, pure);
  check("examples/inspector/preview_handoff.cpp", 105,
        {"PreviewHost::handoff(", "edit_revision()", "pause_input(", "matches(", "observer_.latest(",
         "keyboard_focus_element_owner", "held_generation", "activate", "resume", "hold"},
        {"request_render(", "with_context(", "test_context(", "dispatch_keystroke(", "pipes.hpp", "sleep_for("});
  check("examples/inspector/preview_snapshot.cpp", 115, {"restored()", "expected_seed_->schema"}, {"parse_preview_start("});
  check("examples/inspector/main.cpp", 80, {"session.attach("}, {"--restore", "preview_restore.hpp"});
  check("examples/component_lab/progress.cpp", 125,
        {"Progress::focus_slider_on_install(", "request_keyboard_focus("},
        {"preview_restore.hpp", "PreviewSeed", "PreviewHost", "--restore"});
  check("tests/devtools/mcpp.toml", 60, {"preview_restore_test.cpp", "preview_first_present_test.cpp", "preview_handoff_test.cpp"});
  check("tests/devtools/preview_handoff_test.cpp", 125,
        {"TestApp", "handoff hold", "handoff activate", "handoff resume", "set_range_value"});
  check("tests/devtools/preview_restore_test.cpp", 100,
        {"parse_preview_seed(", "parse_preview_start("}, {"TestApp", "preview_host.hpp"});
  check("tests/devtools/preview_first_present_test.cpp", 100, {"TestApp", "observe_first(", "restored()"});
}

void supervisor() {
  check("scripts/dev/preview_transition.py", 50,
        {"class Transition", "perf_counter_ns()", "def exclusive(", "blocking=False", "report_ns("},
        {"subprocess", "import os", "open(", "preview_rebuild", "preview_client"});
  check("tests/ci/preview_transition_fixture_test.py", 80,
        {"Transition()", "assertRaisesRegex(", "already in progress", "launch_to_ready"});
  check("scripts/dev/preview_identity.py", 35,
        {"def window_identity(", "restore_prefix", "schema", "capture", "adapter"},
        {"subprocess", "import os", "open(", "eval(", "preview_rebuild"});
  check("tests/ci/preview_identity_fixture_test.py", 125, {"Client(", "assertRaises(", "schema=", "handoff"});
  check("scripts/dev/preview_state.py", 135,
        {"def from_frames(", "def migrate(", "def wire(", "demo/slider", "fraction", "legacy_hint"},
        {"preview_session", "preview_client", "preview_pipes", "preview_rebuild", "subprocess", "open(",
         "os.environ", "import socket", "pickle", "eval("});
  check("scripts/dev/preview_rebuild.py", 155,
        {"class Supervisor", "from preview_state import", "TemporaryDirectory(", "stage(", "Child(",
         "Client(", "--restore", "snapshot(old.client)", "snapshot(client)", "migrate(", "wire(", "retire(",
         "client.schema", "old.client, 'hold'", "client, 'activate'", "old.client, 'resume'",
         "timing.mark('launch_to_ready')", "timing.mark('retire')", "timing_ns="},
        {"def migrate(", "subprocess", "capture=True", "os.pipe(", "import socket", "pickle", "eval("});
  check("scripts/dev/rebuild_progress.py", 85,
        {"Supervisor(", "--schema", "run.rebuild(", "--probe-source", "from preview_source_probe import probe"},
        {"subprocess", "Child(", "def migrate(", "os.pipe(", "write_text(", "build.ninja"});
  check("tests/ci/preview_state_fixture_test.py", 165, {"migrate(", "wire(", "assertRaises("});
  check("tests/ci/preview_rebuild_fixture_test.py", 185, {"Supervisor(", "rollback(", "assertRaises("});
  check("tests/ci/preview_rebuild_probe.py", 110,
        {"run.rebuild(", "run.pid", "TimeoutError", "demo/slider", "physical='unverified'"},
        {"capture=True", "subprocess.Popen", "os.pipe("});
  check("tests/ci/preview_source_workspace.py", 165,
        {"def source_workspace(", "TemporaryDirectory(", "build.ninja", "link_edges(", "lab_preview", "deps.rsp"},
        {"subprocess", "os.system", "eval(", "preview_pipes", "rmtree("});
  check("tests/ci/preview_source_probe.py", 125,
        {"source_workspace(directory)", "policy.hpp", "step.hpp", "#error", "CalledProcessError", "run.rebuild(",
         "previous.pid", "snapshot(run.client)", "physical='unverified'", "build_preview(session.ROOT"},
        {"subprocess.Popen", "capture=True", "os.pipe(", "build.ninja", "print(", "os.system("});
  check("tests/ci/preview_source_workspace_fixture_test.py", 180,
        {"source_workspace(", "assertRaises", "test_cleanup_even_when_preparation_or_the_experiment_fails"});
  check("tests/ci/preview_source_probe_fixture_test.py", 135,
        {"test_reject_false_success", "unrelated", "live-old", "stale", "assertRaises("});
}
} // namespace

int main() try {
  restore();
  supervisor();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
