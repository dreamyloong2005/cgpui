#include "system_input.hpp"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>

namespace dock_test {
namespace {

HWND owned(const Record& record) {
  const auto surface = record.window->native_surface();
  const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
  if (!win || !win->hwnd) return nullptr;
  const auto hwnd = static_cast<HWND>(win->hwnd);
  DWORD owner = 0;
  if (GetWindowThreadProcessId(hwnd, &owner) != GetCurrentThreadId() ||
      owner != GetCurrentProcessId()) return nullptr;
  return hwnd;
}

} // namespace

const char* input_name() { return "win32-queue"; }

bool active(const Record& window) {
  const auto hwnd = owned(window);
  return hwnd && GetActiveWindow() == hwnd && GetFocus() == hwnd;
}

bool captured(const Record& window) {
  const auto hwnd = owned(window);
  return hwnd && GetCapture() == hwnd;
}

bool send(const Record& source, Input input, cgpui::Point p) {
  const auto hwnd = owned(source);
  if (!hwnd) return false;
  if (input == Input::activate) {
    SetActiveWindow(hwnd);
    return GetActiveWindow() == hwnd;
  }
  if (input == Input::close)
    return active(source) && GetWindow(hwnd, GW_OWNER) && PostMessageW(hwnd, WM_CLOSE, 0, 0);
  if (input == Input::escape) {
    return active(source) && PostMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 1) &&
           PostMessageW(hwnd, WM_KEYUP, VK_ESCAPE, static_cast<LPARAM>(0xc0000001u));
  }
  // Use the window DPI, not a process-wide or primary-monitor scale. A
  // captured drag can have negative coordinates when returning to the left.
  const auto dpi = GetDpiForWindow(hwnd);
  const auto x = std::round(p.x * dpi / 96.0);
  const auto y = std::round(p.y * dpi / 96.0);
  if (!dpi || !(x >= -32768 && x <= 32767 && y >= -32768 && y <= 32767)) return false;
  const UINT msg = input == Input::move ? WM_MOUSEMOVE :
                   input == Input::down ? WM_LBUTTONDOWN : WM_LBUTTONUP;
  if (input == Input::move && !captured(source)) return false;
  return PostMessageW(hwnd, msg, input == Input::up ? 0 : MK_LBUTTON,
                      MAKELPARAM(static_cast<SHORT>(x), static_cast<SHORT>(y))) != FALSE;
}

} // namespace dock_test
