#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string check(const std::string& file, int limit, std::initializer_list<const char*> required,
                  std::initializer_list<const char*> forbidden = {}) {
  std::ifstream in(std::filesystem::path(CGPUI_SOURCE_ROOT) / file);
  if (!in) throw std::runtime_error("Missing " + file);
  std::string text{std::istreambuf_iterator<char>(in), {}};
  if (std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error(file + " exceeds module budget");
  for (const char* s : required)
    if (!text.contains(s)) throw std::runtime_error(file + " missing " + s);
  for (const char* s : forbidden)
    if (text.contains(s)) throw std::runtime_error(file + " contains " + s);
  return text;
}

void transport() {
  const auto isolated = {"FrameObserver", "WindowRuntime", "Progress", "request_capture", "getenv(",
                         "std::cout", "std::cin", "socket(", "listen(", "connect("};
  check("examples/inspector/pipes.hpp", 45,
        {"class Pipes", "struct State;", "receive()", "send(", "clean_eof()"}, isolated);
  check("examples/inspector/pipes_io.hpp", 40, {"class PipeIO", "read(", "write("}, isolated);
  check("examples/inspector/pipes.cpp", 140,
        {"max_line = 512", "writer.join()", "16 * 1024 * 1024", "sending.wait(", "state.awaiting",
         "write_deadline", "state.clean_eof = count == -1", "Pipes::first_frame()", "seconds(10)"}, isolated);
  check("examples/inspector/pipes_win32.cpp", 95,
        {"FILE_TYPE_PIPE", "GetStdHandle", "PeekNamedPipe", "PIPE_NOWAIT", "HANDLE_FLAG_INHERIT"}, isolated);
  check("examples/inspector/pipes_posix.cpp", 100,
        {"S_ISFIFO", "FD_CLOEXEC", "O_NONBLOCK", "SIGPIPE", "::poll("}, isolated);
  check("scripts/dev/preview_pipes.py", 165,
        {"os.pipe()", "pass_fds", "handle_list", "close_fds=True", "worker.join(timeout)", "process.wait("},
        {"shell=True", "import socket", "eval(", "pickle", "client.call("});
}

void launch() {
  check("examples/inspector/mcpp.toml", 40,
        {"targets.lab_preview]", "preview.cpp", "pipes_win32.cpp", "pipes_posix.cpp", "pipes.cpp",
         "preview_host.cpp", "preview_snapshot.cpp", "preview_commands.cpp", "preview_controls.cpp", "preview_ready.cpp"});
  check("examples/inspector/main.cpp", 80, {"session.attach("}, {"--pipes", "PreviewHost", "pipes.hpp"});
  const auto bootstrap = check("examples/inspector/preview.cpp", 65,
        {"--pipes", "--allow-capture", "pipes.receive()", "pipes.connected()", "pipes.clean_eof()",
         "cancel_timer(", "application.quit()", "pipes.first_frame()", "host->start(*first)", "Application::create()"},
        {"getenv(", "std::cout", "std::cin", "session.attach(", "request_capture(", "parse_live_config("});
  if (bootstrap.find("pipes.close()") > bootstrap.find("application.quit()"))
    throw std::runtime_error("Release preview transport before native teardown");
  if (bootstrap.find("pipes.first_frame()") > bootstrap.find("Application::create()"))
    throw std::runtime_error("Do not allocate native resources before the initial frame");
  check("examples/inspector/preview_host.hpp", 70,
        {"class PreviewHost", "PreviewProtocol", "CaptureTicket", "steady_clock"}, {"pipes.hpp", "std::thread"});
  check("examples/inspector/preview_host.cpp", 110,
        {"deadline_", "ticket_.cancel()", "request_.generation", "allow_capture_", "devtools::pick(", ".exact",
         "ObservationStatus::unavailable", "requested_a_", "requested_b_"},
        {"pipes.hpp", "std::this_thread", "std::filesystem", "dispatch_keystroke("});
  check("examples/inspector/preview_commands.cpp", 115,
        {"with_context(", "test_context()", "accessibility_snapshot()", "parse_live_config(", "live_.apply(",
         "ticket_.pixels()", "ticket_.frame()"},
        {"std::filesystem", "last_frame_pixels", "std::this_thread", "system("});
  check("examples/inspector/preview_snapshot.cpp", 115,
        {"progress_percent(", "demo/bar", "demo/slider", "native_surface()", "adapter_luid", "startup_.poll("},
        {".text", ".name", "std::cout", "std::filesystem", "getenv(", "request_capture("});
  check("examples/inspector/preview_ready.hpp", 40, {"class PreviewReady", "cancel_pending("},
        {"wayland-client.h", "PreviewHost", "WindowRuntime"});
  check("examples/inspector/preview_ready.cpp", 85,
        {"wl_display_sync(", "wl_surface_frame(", "wl_callback_destroy(", "frame_limit_", "Stage::complete"},
        {"wl_display_roundtrip", "wl_display_dispatch", "sleep_for(", "vkDestroy", "request_render("});
  check("examples/inspector/preview_controls.cpp", 75,
        {"progress_controls(", "demo/controls", "AccessibilityRole::text_input", "valid_bounds("},
        {".text", ".name", "std::filesystem", "request_capture(", "WindowRuntime"});
}

void driver() {
  check("scripts/dev/preview_build.py", 45,
        {"build.ps1", "build.sh", "select_artifacts(", "lab_preview", "parse_build(", "TRIPLES[", "os.X_OK"},
        {"shell=True", "print(", "eval(", "os.pipe(", "preview_pipes", "preview_client"});
  check("scripts/dev/preview_session.py", 135,
        {"build_preview(ROOT, tmp, jobs)", "sha256(payload)", "--allow-capture", "child.finish()"},
        {"shell=True", "print(build.stdout", "eval(", "os.pipe()"});
  check("scripts/dev/preview_client.py", 150, {"class Client", "positive(", "validate_frame(", "decode("},
        {"subprocess", "os.environ", "write_bytes", "pickle", "eval("});
  check("scripts/dev/preview_controls.py", 45, {"control_fields(", "CONTROL_KEYS", "number"},
        {"subprocess", "os.environ", "write_bytes", "pickle", "eval("});
  check("tests/ci/preview_controls_probe.py", 100, {"exercise_controls(", "code='denied'", "code='rejected'", "sample_slider("},
        {"time.sleep(", "write_bytes", "os.pipe()"});
  check("tests/ci/preview_slider_probe.py", 50, {"sample_slider(", "encode(", "reply.pixels", "demo/controls"},
        {"write_bytes", "os.environ", "subprocess", "client.call("});
  check("tests/ci/preview_controls_fixture_test.py", 65, {"sample_slider(", "assertRaises(", "srgb", "linear"});
  check("scripts/dev/preview_image.py", 45,
        {"def export(", "16 * 1024 * 1024", "sRGB", "gAMA", "open('xb')"},
        {"subprocess", "os.environ", "preview_pipes", "client.call("});
  check("tests/ci/preview_session_probe.py", 145,
        {"code='denied'", "code='stale'", "code='timeout'", "code='rejected'", "child.finish()", "sample("},
        {"time.sleep(", "write_bytes", "os.pipe()"});
  check("tests/ci/preview_disconnect_probe.py", 65,
        {"Client(", "expect_disconnect(", "status != 4", "5 - elapsed", "eof.is_set()", "startup", "connected"},
        {"time.sleep(", "write_bytes", "capture=True", "subprocess.Popen"});
  check("tests/ci/preview_disconnect_fixture_test.py", 65, {"expect_disconnect(", "assertRaises(", "TimeoutExpired"});
  check("tests/ci/preview_client_fixture_test.py", 165, {"Client(", "assertRaises("});
  check("tests/ci/preview_pipes_fixture_test.py", 185, {"child.exchange(", "assertRaises(", "child.finish("});
  check("tests/ci/preview_session_fixture_test.py", 145, {"preview.main(", "assertRaises(", "export("});
}
} // namespace

int main() try {
  check("packages/devtools/mcpp.toml", 35, {"src/devtools/session/*.cpp"}, {"examples/"});
  check("include/cgpui/devtools/preview_protocol.hpp", 45,
        {"class PreviewProtocol", "PreviewRequest decode(", "enum class PreviewOp"},
        {"windows.h", "unistd.h", "WindowRuntime", "thread", "from_chars(", "examples/"});
  check("src/devtools/session/preview_protocol.cpp", 95, {"PreviewProtocol::decode(", "last_id_", "from_chars("},
        {"WindowRuntime", "examples/", "getenv(", "request_capture", "std::filesystem"});
  check("tests/devtools/mcpp.toml", 60,
        {"preview_protocol_test.cpp", "preview_snapshot_test.cpp", "preview_resize_test.cpp", "preview_ready_test.cpp"});
  check("tests/ui/mcpp.toml", 250, {"window_runtime_setup_timer_test.cpp", "test_context_window_input_test.cpp"});
  check("src/ui/runtime_run.cpp", 141, {"schedule_next_timer_wakeup();"}, {"PreviewHost", "devtools/"});
  transport();
  launch();
  driver();
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
