#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  const auto manifest = check("tests/dock/mcpp.toml", 80,
      {"[targets.lab_dock_placement]", "main = \"placement_main.cpp\"", "placement_sequence_test.cpp",
       "placement_sequence.cpp", "placement_probe.cpp", "placement_macos.mm", "placement_win32.cpp",
       "placement_x11.cpp", "native_probe_loop.cpp", "native_probe_loop_macos.mm", "probe_loop_test.cpp", "[test]"});
  if (manifest.substr(manifest.find("[test]")).contains("placement_main.cpp"))
    throw std::runtime_error("window manager requests must be opt-in");
  for (const auto* file : {"native.cpp", "system_main.cpp", "placement_main.cpp", "manual_main.cpp"})
    check("tests/dock/" + std::string(file), 280,
          {"native_probe::configure_probe_loop(", "native_probe::stop_platform_probe("},
          {".application.quit()", "NSApp"});
  check("tests/support/native_probe_loop.hpp", 25, {"configure_probe_loop(", "stop_platform_probe("},
        {"AppKit", "app.quit()", "window_runtime.hpp"});
  check("tests/support/native_probe_loop.cpp", 20, {"app.quit()"}, {"AppKit"});
  check("tests/support/native_probe_loop_macos.mm", 60,
        {"NSApplicationWillTerminateNotification", "std::_Exit(EXIT_FAILURE)", "request_initial_redraw = false",
         "setup(runtime)", "[NSApp stop:nil]", "NSEventTypeApplicationDefined"}, {"[NSApp terminate:"});
  check("tests/dock/probe_loop_test.cpp", 55, {"frames.finished_now(", "app.quits", "Result::failed"});
  const inspector_guard::Keys platform{
      "windows.h", "AppKit/", "xcb/", "request_display_state(", "TestApp", "handle_event(",
      "request_capture(", "refresh_displays(", "sleep_for(", "system_input.hpp"};
  check("tests/dock/placement_main.cpp", 85,
        {"Win32DesktopTestLease", "try_exclusive", "schedule_repeating_timer(", "physical=unverified",
         "app->run(", "state.finished_now(", "state.passed("}, platform);
  check("tests/dock/placement_request.hpp", 26,
        {"placement_supported(", "observed_placement_state(", "request_placement_state(",
         "supports_normal_position = true", "supports_normal_position = false", "observed_normal_position("}, platform);
  check("tests/dock/placement_sequence.hpp", 45,
        {"class PlacementSequence", "PlacementSample", "struct NormalPosition", "std::optional<NormalPosition>"},
        {"workspace.hpp", "prelude.hpp", "placement_request.hpp", "windows.h", "WINDOWPLACEMENT"});
  check("tests/dock/placement_sequence.cpp", 65,
        {"PlacementSequence::observe(", "sample.native", "sample.desktop", "sample.restore_pending",
         "sample.fresh_viewport", "sample.target_bounds", "Stage::holding", "900ms",
         "baseline_ = sample.normal_position", "position_unchanged(sample.normal_position)"}, platform);
  check("tests/dock/placement_sequence_test.cpp", 95,
        {"roundtrip(", "rejected_hold(", "stale.target_bounds", "stale.fresh_viewport",
         "restore_position(", "held.normal_position.reset()", "shifted.observe(", "missing.observe("}, platform);
  check("tests/dock/placement_probe.hpp", 60, {"class PlacementProbe", "PlacementSequence"}, platform);
  const auto probe = check("tests/dock/placement_probe.cpp", 165,
        {"placement_supported(", "observed_placement_state(", "request_placement_state(",
         "workspace.pending_placement(", "frame->id != native_id_", "latest->key != before_",
         "observed_normal_position(child,", "position_unchanged(observed_normal_position(*live,",
         "case Action::normalize:", "normal_position=unchanged",
         "matches(latest->viewport", "same_device(", "workspace.restore(", "doc.undo()"}, platform);
  if (!(probe.find("observed_normal_position(child,") < probe.find("workspace.restore(") &&
        probe.find("workspace.restore(") < probe.find("position_unchanged(observed_normal_position(*live,") &&
        probe.find("case Action::normalize:") < probe.find("normal_position=unchanged")))
    throw std::runtime_error("normal position must bracket reload and only be confirmed after holding");
  for (const auto* file : {"win32.cpp", "macos.mm", "x11.cpp"})
    check("tests/dock/placement_" + std::string(file), 125,
          {"child.owns_window", "WindowKind::floating", "observed_placement_state(",
           "request_placement_state(", "placement_request.hpp"},
          {"SendInput(", "PostMessage", "SetWindowPos(", "ShowWindow(", "postEvent:", "CGEventPost",
           "xcb_connect(", "xcb_test_fake_input", "xcb_change_property", "xcb_unmap_window"});
  check("tests/dock/placement_win32.cpp", 85,
        {"GetWindowThreadProcessId(", "GetCurrentThreadId()", "GetCurrentProcessId()", "GW_OWNER",
         "IsIconic(", "IsZoomed(", "WS_OVERLAPPEDWINDOW", "EqualRect(", "monitor.rcMonitor",
         "GetWindowPlacement(", "placement.rcNormalPosition", "placement.showCmd", "SW_SHOWMINIMIZED",
         "SW_SHOWMAXIMIZED", "!= native_id"}, {"SetWindowPlacement("});
  check("tests/dock/placement_macos.mm", 90,
        {"[NSThread isMainThread]", "[NSApp windows]", "isZoomed", "NSWindowStyleMaskFullScreen"});
  check("tests/dock/placement_x11.cpp", 125,
        {"resource_id_mask", "XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT", "_NET_SUPPORTING_WM_CHECK",
         "WM_CHANGE_STATE", "\"WM_STATE\"", "XCB_MAP_STATE_VIEWABLE", "xcb_map_window_checked(",
         "x11::window_state(", "MaximizePolicy::both_axes"});
  check("examples/dock/desktop_linux.cpp", 150,
        {"xcb_get_geometry(w->connection, w->client)", "client_size", "border_width", "xcb_connection_has_error("},
        {"r.viewport_size"});
  check("examples/dock/x11_window_state.hpp", 45,
        {"MaximizePolicy::either_axis", "MaximizePolicy::both_axes", "horizontal && vertical"});
  check("tests/dock/x11_window_state_test.cpp", 55, {"MaximizePolicy::both_axes", "axis, axis"});
  check("scripts/dev/dock_placement_events.py", 50,
        {"'normal', 'minimized', 'maximized', 'fullscreen'", "software=0", "physical=unverified",
         "normal_position=unchanged", "held=restore requesting=normal", "endswith(", "lines != expected"},
        {"subprocess", "ctypes", "os.environ"});
  const auto batch = check("scripts/dev/check_dock_placement.py", 80,
        {"CGPUI_LINUX_BACKEND", "CGPUI_RENDERER", "for state in STATES:", "timeout=45",
         "result.returncode", "result.stdout.decode('utf-8')", "check(output,", "adapter != current",
         "subprocess.run(", "digest(probe) != identity", "subprocess.TimeoutExpired", "error.output",
         "states=4 physical=unverified"},
        {"shell=True", "text=True", "SendInput", "PostMessage", "--allow-software", "ctypes"});
  if (!(batch.find("for state in STATES:") < batch.find("digest(probe) != identity") &&
        batch.find("digest(probe) != identity") < batch.find("subprocess.run(") &&
        batch.find("subprocess.run(") < batch.rfind("digest(probe) != identity")))
    throw std::runtime_error("each Dock launch must be bracketed by executable checks");
  check("tests/ci/dock_placement_fixture_test.py", 160,
        {"test_ordered_state_logs(", "test_invalid_evidence(", "test_platform_commands_and_scope(",
         "test_fail_fast_without_success(", "test_executable_identity(", "test_incompatible_options_never_launch("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
