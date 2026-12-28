#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include "desktop.hpp"

#include <windows.h>
#include <shellscalingapi.h>

#include <cmath>

namespace lab::dock {
using namespace cgpui;
namespace {

HWND handle(const Desktop::Record& record) {
  const auto surface = record.window->native_surface();
  const auto* win = std::get_if<Win32SurfaceHandle>(&surface);
  return win ? static_cast<HWND>(win->hwnd) : nullptr;
}

// Desktop origins have one common unit. Client pixels use each HWND's DPI.
float scale() { return GetDpiForSystem() / 96.0F; }

BOOL CALLBACK monitor(HMONITOR h, HDC, LPRECT, LPARAM data) {
  auto& list = *reinterpret_cast<std::vector<DockDisplay>*>(data);
  MONITORINFO info{sizeof(MONITORINFO)};
  // Discard a torn enumeration rather than moving windows off a monitor
  // whose work area or effective DPI could not be queried.
  if (!GetMonitorInfoW(h, &info)) return FALSE;
  UINT x, y;
  const float unit = scale();
  if (FAILED(GetDpiForMonitor(h, MDT_EFFECTIVE_DPI, &x, &y)) || !x || !y ||
      unit <= 0 || info.rcWork.right <= info.rcWork.left || info.rcWork.bottom <= info.rcWork.top)
    return FALSE;
  const float dpi = x / 96.0F;
  const auto r = info.rcWork;
  list.push_back({{{r.left / unit, r.top / unit},
                   {(r.right - r.left) / unit, (r.bottom - r.top) / unit}}, dpi / unit, dpi});
  return TRUE;
}

std::vector<DockDisplay> outputs() {
  std::vector<DockDisplay> result;
  if (!EnumDisplayMonitors(nullptr, nullptr, monitor, reinterpret_cast<LPARAM>(&result)))
    return {};
  return result;
}

class WindowsDesktop final : public Desktop {
 public:
  System system(const Record& r) const override {
    return handle(r) ? System::win32 : System::unavailable;
  }

  std::vector<DockDisplay> displays(const Record&) const override { return outputs(); }

  std::optional<Frame> frame(const Record& r) const override {
    const auto hwnd = handle(r);
    RECT outer{}, inner{};
    POINT client{};
    if (!hwnd || IsIconic(hwnd) || !GetWindowRect(hwnd, &outer) ||
        !GetClientRect(hwnd, &inner) || !ClientToScreen(hwnd, &client)) return {};
    const float dpi = GetDpiForWindow(hwnd) / 96.0F;
    if (dpi <= 0) return {};
    const float unit = scale();
    return Frame{{{outer.left / unit, outer.top / unit}, {inner.right / dpi, inner.bottom / dpi}},
                 {(outer.right - outer.left - inner.right) / dpi,
                  (outer.bottom - outer.top - inner.bottom) / dpi},
                 {{client.x / unit, client.y / unit}, dpi / unit},
                 reinterpret_cast<std::uintptr_t>(hwnd)};
  }

  std::uintptr_t hit(const Record&, Point p) const override {
    const POINT screen{std::lround(p.x * scale()), std::lround(p.y * scale())};
    return reinterpret_cast<std::uintptr_t>(WindowFromPoint(screen));
  }

  void prepare(WindowOptions& options, Rect bounds, const Record* main) const override {
    if (!main) bounds = constrain_dock_frame(bounds, {}, outputs());
    options.descriptor.position = Point{bounds.origin.x * scale(), bounds.origin.y * scale()};
    options.size(bounds.size);
  }

  bool apply(const Record& r, Rect bounds) const override {
    const auto hwnd = handle(r);
    constexpr UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    const auto x = std::lround(bounds.origin.x * scale());
    const auto y = std::lround(bounds.origin.y * scale());
    // Moving may synchronously change DPI and nonclient metrics.
    if (!hwnd || !SetWindowPos(hwnd, nullptr, x, y, 0, 0, flags | SWP_NOSIZE)) return false;
    const auto moved = frame(r);
    if (!moved) return false;
    const auto dpi = moved->client.units_per_pixel * scale();
    const auto w = std::lround((bounds.size.width + moved->decoration.width) * dpi);
    const auto h = std::lround((bounds.size.height + moved->decoration.height) * dpi);
    return SetWindowPos(hwnd, nullptr, x, y, w, h, flags) != FALSE;
  }
};

} // namespace

const Desktop& native_desktop() {
  static WindowsDesktop desktop;
  return desktop;
}

} // namespace lab::dock
