// Human-operated scene. The external instrument, not this process, measures latency.
#include "optical_session.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../../examples/component_lab/window.hpp"
#include "../support/native_probe_surface.hpp"
#ifdef _WIN32
#include "../support/win32_desktop_test_support.hpp"
#endif

#include <iostream>

int main(int argc, char** argv) {
  if (argc != 2 || !optical::valid_clock_id(argv[1])) {
    std::cerr << "Usage: lab_progress_optical CLOCK_ID ([A-Za-z0-9_-]{1,64})\n";
    return 2;
  }
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
#endif
  optical::Session session(argv[1], std::cout);
  lab::Progress scene;
  scene.focus_slider_on_install();
  const int status = lab::run(scene, "CGPUI - Progress optical", [&](const cgpui::ViewContext& cx) {
    if (!session.observe(native_probe::system_of(cx, cx.window_runtime_id), cx.renderer.backend_info(),
                         cx.viewport_size, cx.scale.value, cx.diagnostics_snapshot().last_frame_statistics))
      cx.application.quit();
  });
  if (!session.finish(status)) {
    std::cerr << "Incomplete Progress run or unstable hardware, window, scale or frame\n";
    return 3;
  }
  return 0;
}
