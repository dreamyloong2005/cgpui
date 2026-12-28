#include "cgpui/platform/platform.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <iostream>

namespace {
using namespace cgpui;

// No GPU, sleeps, input injection or manually synthesized paints. If each
// wake re-invalidates the top window, a sibling can stay dirty indefinitely.
struct PaintLoop {
  PlatformApplication& app;
  std::array<std::unique_ptr<PlatformWindow>, 3> windows;
  unsigned paints[3]{}, turns = 0, skipped[3]{};
  bool active = false, in_paint = false, nested = false, timed_out = false;
  ULONGLONG deadline = 0;

  void event(unsigned index, const PlatformEvent& event) {
    if (!active) return;
    if (std::holds_alternative<WindowWakeupRequested>(event) && index == 0) {
      if (GetTickCount64() >= deadline) {
        timed_out = true;
        app.quit();
      } else if (++turns > 64) {
        app.quit();
      } else {
        for (const auto& window : windows) window->request_redraw();
      }
    }
    if (!turns || !std::holds_alternative<WindowRedrawRequested>(event)) return;
    if (in_paint) nested = true;
    in_paint = true;
    ++paints[index];
    for (unsigned other = 0; other < windows.size(); ++other) {
      if (other == index) continue;
      const auto surface = std::get<Win32SurfaceHandle>(windows[other]->native_surface());
      if (GetUpdateRect(static_cast<HWND>(surface.hwnd), nullptr, FALSE)) ++skipped[other];
    }
    app.request_wakeup();
    in_paint = false;
  }

  int run() {
    WindowDescriptor descriptor{.title = "CGPUI paint fairness", .size = {160, 90}};
    auto root = app.create_window(descriptor, [&](const auto& e) { event(0, e); });
    if (!root) return 2;
    windows[0] = std::move(*root);
    for (unsigned i = 1; i < windows.size(); ++i) {
      auto child = app.create_child_window(descriptor, *windows[0], [&, i](const auto& e) { event(i, e); });
      if (!child) return 3;
      windows[i] = std::move(*child);
    }
    active = true;
    deadline = GetTickCount64() + 5'000;
    app.request_wakeup_after(5'000);
    app.request_wakeup();
    const int result = app.run();
    active = false;
    app.cancel_wakeup_after();
    std::cout << "turns=" << turns << " root=" << paints[0] << " child=" << paints[1]
              << " sibling=" << paints[2] << " root_pending=" << skipped[0]
              << " child_pending=" << skipped[1] << " sibling_pending=" << skipped[2] << '\n';
    if (result || timed_out || turns != 65 || nested) return 4;
    // Always picking the first dirty peer would still starve a third surface.
    for (auto count : paints) if (count < 8) return 5;
    return 0;
  }
};
} // namespace

int main() {
  auto app = cgpui::create_platform_application();
  return app ? PaintLoop{**app}.run() : 1;
}
