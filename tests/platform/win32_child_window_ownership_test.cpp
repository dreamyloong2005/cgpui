#include "cgpui/platform/platform.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string_view>

namespace {
bool has_title(HWND hwnd, std::wstring_view expected) {
  wchar_t title[80]{};
  const auto length = GetWindowTextW(hwnd, title, 80);
  return length > 0 && std::wstring_view(title, length) == expected;
}
} // namespace

int main() {
  auto app = cgpui::create_platform_application();
  if (!app) {
    return 1;
  }
  auto parent = (*app)->create_window(
      cgpui::WindowDescriptor{.title = "CGPUI Win32 Parent"},
      [](const cgpui::PlatformEvent&) {});
  if (!parent) {
    return 2;
  }
  auto child = (*app)->create_child_window(
      cgpui::WindowDescriptor{.title = "CGPUI Win32 Child"},
      **parent,
      [](const cgpui::PlatformEvent&) {});
  if (!child) {
    return 3;
  }
  const auto parent_surface = std::get<cgpui::Win32SurfaceHandle>(
      (*parent)->native_surface());
  const auto child_surface = std::get<cgpui::Win32SurfaceHandle>(
      (*child)->native_surface());
  const auto parent_hwnd = static_cast<HWND>(parent_surface.hwnd);
  const auto child_hwnd = static_cast<HWND>(child_surface.hwnd);
  if (parent_hwnd == nullptr || child_hwnd == nullptr) {
    return 4;
  }
  if (!has_title(parent_hwnd, L"CGPUI Win32 Parent") ||
      !has_title(child_hwnd, L"CGPUI Win32 Child")) return 6;
  (*child)->set_title("CGPUI \xe5\xad\x90");
  if (!has_title(child_hwnd, L"CGPUI \u5b50") ||
      !has_title(parent_hwnd, L"CGPUI Win32 Parent")) return 7;
  return GetWindow(child_hwnd, GW_OWNER) == parent_hwnd &&
          (GetWindowLongPtrW(child_hwnd, GWL_STYLE) & WS_CHILD) == 0
      ? 0
      : 5;
}
