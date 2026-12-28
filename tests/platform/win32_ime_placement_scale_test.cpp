#include "cgpui/platform/platform.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <imm.h>

#include <iostream>
#include <variant>

namespace {

// Synthetic DPI messages, real IMM32 forms. No input method is selected
// or driven, and the logical caret does not move between scale changes.
bool check_forms(HIMC context, UINT dpi, POINT anchor, RECT exclusion) {
  COMPOSITIONFORM composition{};
  CANDIDATEFORM candidate{};
  if (!ImmGetCompositionWindow(context, &composition) ||
      !ImmGetCandidateWindow(context, 0, &candidate)) {
    std::cerr << dpi << " DPI: cannot read IMM32 forms\n";
    return false;
  }
  const auto point = composition.ptCurrentPos;
  const auto caret = candidate.ptCurrentPos;
  const auto area = candidate.rcArea;
  if (composition.dwStyle == CFS_POINT && point.x == anchor.x && point.y == anchor.y &&
      candidate.dwIndex == 0 && candidate.dwStyle == CFS_EXCLUDE &&
      caret.x == exclusion.left && caret.y == exclusion.top && EqualRect(&area, &exclusion))
    return true;
  std::cerr << dpi << " DPI: anchor=" << point.x << ',' << point.y
            << " caret=" << caret.x << ',' << caret.y << " area=" << area.left << ','
            << area.top << ',' << area.right << ',' << area.bottom
            << " styles=" << composition.dwStyle << ',' << candidate.dwStyle << '\n';
  return false;
}

bool scale(cgpui::PlatformWindow& window, HWND hwnd, UINT dpi) {
  RECT suggested{};
  if (!GetWindowRect(hwnd, &suggested)) return false;
  SendMessageW(hwnd, WM_DPICHANGED, MAKEWPARAM(dpi, dpi),
               reinterpret_cast<LPARAM>(&suggested));
  return window.state().scale.value == dpi / 96.0F;
}

bool focus(cgpui::PlatformWindow& window, HWND hwnd) {
  SetFocus(hwnd);
  return GetFocus() == hwnd && window.lifecycle_state().focused;
}

int exercise(cgpui::PlatformWindow& window, HWND hwnd,
             cgpui::PlatformWindow& child, HWND other, HIMC context) {
  const auto current = ImmGetContext(hwnd);
  if (current) ImmReleaseContext(hwnd, current);
  const auto shared = ImmGetContext(other);
  if (shared) ImmReleaseContext(other, shared);
  if (current != context || shared != context) return 5;
  if (!focus(window, hwnd) || !scale(window, hwnd, 144)) return 6;
  window.set_ime_text_input_placement(cgpui::ImeTextInputPlacement{
      .rect = {{24, 36}, {2, 20}}, .candidate_rect = cgpui::Rect{{30, 42}, {6, 18}}});
  if (!check_forms(context, 144, {36, 54}, {45, 63, 54, 90})) return 7;
  if (!scale(window, hwnd, 96) || !check_forms(context, 96, {24, 36}, {30, 42, 36, 60})) return 8;
  if (!scale(window, hwnd, 144) || !check_forms(context, 144, {36, 54}, {45, 63, 54, 90})) return 9;
  // Both HWNDs use one private HIMC. Background setters and scale changes
  // must never move a foreground candidate. Refocus without another setter.
  child.set_ime_text_input_placement(cgpui::ImeTextInputPlacement{.rect = {{10, 20}, {4, 8}}});
  if (!scale(child, other, 192) || !check_forms(context, 144, {36, 54}, {45, 63, 54, 90})) return 11;
  if (!focus(child, other) || !check_forms(context, 192, {20, 40}, {20, 40, 28, 56})) return 12;
  if (!scale(window, hwnd, 96) || !check_forms(context, 192, {20, 40}, {20, 40, 28, 56})) return 13;
  if (!focus(window, hwnd) || !check_forms(context, 96, {24, 36}, {30, 42, 36, 60})) return 14;
  return 0;
}

} // namespace

int main() {
  auto app = cgpui::create_platform_application();
  if (!app) return 1;
  auto window = (*app)->create_window(
      cgpui::WindowDescriptor{.title = "CGPUI IME placement scale test",
                              .size = cgpui::Size{320.0F, 240.0F}},
      [](const cgpui::PlatformEvent&) {});
  if (!window) return 2;
  const cgpui::NativeSurfaceHandle native = (*window)->native_surface();
  const auto* surface = std::get_if<cgpui::Win32SurfaceHandle>(&native);
  if (surface == nullptr || surface->hwnd == nullptr) return 3;
  auto* hwnd = static_cast<HWND>(surface->hwnd);
  auto child = (*app)->create_child_window(
      {.title = "IME child", .size = {240, 160}}, **window, [](const cgpui::PlatformEvent&) {});
  if (!child) return 2;
  const auto child_surface = (*child)->native_surface();
  const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&child_surface);
  if (!win || !win->hwnd || win->hwnd == hwnd) return 3;
  auto* other = static_cast<HWND>(win->hwnd);
  // Do not mutate the thread's shared default input context.
  const HIMC context = ImmCreateContext();
  if (!context) {
    std::cerr << "private IMM32 context unavailable\n";
    return 4;
  }
  const HIMC previous = ImmAssociateContext(hwnd, context);
  const HIMC old_child = ImmAssociateContext(other, context);
  const int result = exercise(**window, hwnd, **child, other, context);
  const HIMC detached_child = ImmAssociateContext(other, old_child);
  const HIMC detached = ImmAssociateContext(hwnd, previous);
  if (!ImmDestroyContext(context) || detached != context || detached_child != context) return 10;
  return result;
}
