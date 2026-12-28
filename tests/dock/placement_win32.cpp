#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include "placement_request.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_window_options.hpp"

#include <windows.h>

namespace dock_test {
namespace {
using State = cgpui::PlatformWindowDisplayState;

bool local(HWND hwnd) {
  DWORD process = 0;
  return hwnd && GetWindowThreadProcessId(hwnd, &process) == GetCurrentThreadId() &&
         process == GetCurrentProcessId();
}

HWND owned(const cgpui::WindowRuntimeRecord& child) {
  if (!child.active || !child.owns_window || !child.window || !child.parent_runtime_id.value ||
      child.descriptor.kind != cgpui::WindowKind::floating ||
      child.window->lifecycle_state().close_requested) return nullptr;
  const auto surface = child.window->native_surface();
  const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
  const auto hwnd = win ? static_cast<HWND>(win->hwnd) : nullptr;
  if (!local(hwnd) || !local(GetWindow(hwnd, GW_OWNER)) || !IsWindowVisible(hwnd)) return nullptr;
  return hwnd;
}
} // namespace

bool placement_supported(const cgpui::WindowRuntimeRecord& child) {
  return owned(child) != nullptr;
}

std::optional<NormalPosition> observed_normal_position(const cgpui::WindowRuntimeRecord& child,
    std::uintptr_t native_id, State target) {
  // GetWindowRect is not the restore position while iconic or zoomed.
  const auto hwnd = owned(child);
  if (!hwnd || reinterpret_cast<std::uintptr_t>(hwnd) != native_id ||
      (target != State::minimized && target != State::maximized)) return {};
  const UINT expected = target == State::minimized ? SW_SHOWMINIMIZED : SW_SHOWMAXIMIZED;
  WINDOWPLACEMENT placement{.length = sizeof(WINDOWPLACEMENT)};
  if (observed_placement_state(child) != target || !GetWindowPlacement(hwnd, &placement) ||
      placement.showCmd != expected || observed_placement_state(child) != target ||
      owned(child) != hwnd) return {};
  const auto& rect = placement.rcNormalPosition;
  if (rect.right <= rect.left || rect.bottom <= rect.top) return {};
  return NormalPosition{rect.left, rect.top, rect.right, rect.bottom};
}

std::optional<State> observed_placement_state(const cgpui::WindowRuntimeRecord& child) {
  const auto hwnd = owned(child);
  if (!hwnd) return {};
  if (IsIconic(hwnd)) return State::minimized;
  if (IsZoomed(hwnd)) return State::maximized;

  // The Dock float normally has the complete system frame. Win32 fullscreen
  // removes that frame and covers the monitor, not merely its work area.
  const auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
  if ((style & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW) return State::normal;
  if (!style || (style & WS_OVERLAPPEDWINDOW)) return {};
  MONITORINFO monitor{.cbSize = sizeof(MONITORINFO)};
  RECT bounds{};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL), &monitor) ||
      !GetWindowRect(hwnd, &bounds) || !EqualRect(&bounds, &monitor.rcMonitor)) return {};
  return State::fullscreen;
}

bool request_placement_state(const cgpui::WindowRuntimeRecord& child, State target) {
  const auto current = observed_placement_state(child);
  if (!current) return false;
  if (*current == target) return true;
  if (*current != State::normal && target != State::normal) return false;
  return child.window->request_display_state(target);
}

} // namespace dock_test
