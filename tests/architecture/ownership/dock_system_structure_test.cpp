#include "inspector_structure.hpp"

namespace {
using inspector_guard::check;
using inspector_guard::Keys;

// T2's native.cpp deliberately dispatches to CGPUI. The separate system
// probe must fail on a missed OS event rather than retry via that path.
void probe(const std::string& leaf, int limit, Keys required, Keys forbidden = {}) {
  const auto file = "tests/dock/system_" + leaf;
  const auto code = check(file, limit, required, forbidden);
  for (const auto* key : {"native.cpp", "TestContext", "TestApp", "test_context(", "handle_event(",
                          "handle_native_additional_window_event(", "dispatch_pointer_", "dispatch_keystroke(",
                          "dispatch_window_", "dispatch_platform_event(", "dispatch_view_event",
                          ".detach(", ".return_window(", "SendInput(", "mouse_event(", "keybd_event(",
                          "SetCursorPos(", "SetForegroundWindow(", "HWND_BROADCAST", "CGEventPost",
                          "XOpenDisplay(", "xcb_connect(", "XTestFake"})
    if (code.contains(key)) throw std::runtime_error(file + " must not contain " + key);
}

void manifest() {
  const auto package = check("tests/dock/mcpp.toml", 80, {});
  const auto section = [&](const std::string& name, Keys required) {
    const auto start = package.find("[" + name + "]");
    if (start == std::string::npos) throw std::runtime_error("missing " + name);
    const auto block = package.substr(start, package.find("\n[", start) - start);
    for (auto key : required)
      if (!block.contains(key)) throw std::runtime_error(name + " missing " + key);
    return block;
  };
  section("build", {"system_probe.cpp", "system_drag.cpp"});
  section("build", {"drop_desktop.cpp", "native_progress.cpp"});
  const auto progress = check("tests/dock/native_progress.cpp", 55,
        {"NativeProgress::stalled(", "redraw_scheduled", "runtime.schedule_timer(0", "primary_ == before"},
        {"request_redraw", "dispatch_", "sleep_for"});
  if (progress.substr(progress.find("NativeProgress::stalled(")).contains("request_render("))
    throw std::runtime_error("The stall detector must not drive a frame");
  check("tests/dock/native_progress_test.cpp", 65, {"inline_redraw = true", "check_close_on_root(", "checked != 1"});
  check("tests/dock/drop_desktop.cpp", 65, {"delegate_.hit(", "DropDesktop::finish(", "not-queried"},
        {"WindowFromPoint(", "std::cerr", "SendInput(", "workspace.outside("});
  check("tests/dock/native.cpp", 280, {"desktop.begin()", "desktop.finish(", "workspace.outside("});
  check("tests/dock/recovery_test.cpp", 215, {"observed_hit()", "unknown", "multiple"});
  section("target.'cfg(os = \"windows\")'.build", {"system_win32.cpp"});
  section("target.'cfg(os = \"linux\")'.build", {"system_x11.cpp"});
  section("target.'cfg(os = \"macos\")'.build", {"system_macos.mm"});
  section("targets.lab_dock_probe", {"kind = \"bin\"", "main = \"native.cpp\""});
  section("targets.lab_dock_system", {"kind = \"bin\"", "main = \"system_main.cpp\""});
  if (section("test", {"discover ="}).contains("system_main.cpp"))
    throw std::runtime_error("system probe must stay opt-in");
}
} // namespace

int main() try {
  manifest();
  const Keys platform_details = {"windows.h", "AppKit/", "xcb/", "PostMessage", "postEvent:"};
  probe("input.hpp", 45, {"enum class Input", "bool send(", "bool active(", "bool captured("},
        platform_details);
  probe("main.cpp", 100, {"Win32DesktopTestLease", "CGPUI_DOCK_XVFB_PID", "FrameObserver",
                         "schedule_repeating_timer(", "app->run(", "physical=unverified",
                         "--close", "native-close=ok", "redock=ok"}, platform_details);
  probe("probe.hpp", 90, {"system_input.hpp", "class Probe"}, platform_details);
  probe("probe.cpp", 175, {"Probe::tick(", "same_device(", "diagnostics_snapshot(", "undo("},
        platform_details);
  probe("drag.cpp", 190, {"system_probe.hpp", "Input::down", "Input::move", "Input::up",
                         "Input::escape"}, platform_details);
  probe("win32.cpp", 100, {"system_input.hpp", "GetWindowThreadProcessId(", "GetCurrentProcessId(",
                          "GetCurrentThreadId(", "GetActiveWindow(", "GetFocus(", "GetCapture(",
                          "GetDpiForWindow(", "PostMessageW(", "WM_CLOSE"}, {"FindWindow", "EnumWindows("});
  probe("macos.mm", 125, {"system_input.hpp", "[NSApp windows]", "makeKeyAndOrderFront:",
                         "firstResponder", "postEvent:", "pointer_capture_state()"});
  probe("x11.cpp", 165, {"system_input.hpp", "CGPUI_DOCK_XVFB_PID", "SO_PEERCRED", "xcb_get_file_descriptor(",
                        "getuid()", "Xvfb", "private_server(", "xcb_test_fake_input_checked",
                        "xcb_get_input_focus(", "xcb_set_input_focus_checked("});
  check("tests/ci/dock_xvfb_probe.py", 170,
        {"lab_dock_system", "select_artifacts(", "TemporaryDirectory(", "MIT-MAGIC-COOKIE-1",
         "'-nolisten', 'tcp'", "'-auth'", "display != requested", "CGPUI_DOCK_XVFB_PID=str(server.pid)",
         "with private_display(", "server.terminate()", "physical=unverified"},
        {"'--display'", "'--exe'", "shell=True", "'-ac'", "xdotool"});
  check("tests/ci/dock_xvfb_fixture_test.py", 205,
        {"dock.probe(", "self.assertRaises", "assert_not_called()", "subprocess.TimeoutExpired"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
