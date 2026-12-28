// Exercise the production Win32 message loop and USER32 accelerator table.
// Only queue function keys to our own HWNDs; no global input or focus change.
#include "cgpui/platform/platform.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <iterator>
#include <string_view>
#include <variant>

namespace {
using namespace cgpui;

enum class Menu { file, edit, none };
struct Step {
  Menu menu;
  unsigned window;
  UINT key;
  std::string_view action;
  UINT position = 0;
  bool ordinary_key = false;
};

constexpr Step steps[] = {
    {Menu::file, 0, VK_F13, "file.open"},
    {Menu::file, 1, VK_F14, {}}, // disabled even though its accelerator is registered
    {Menu::file, 1, VK_F13, "file.open"},
    {Menu::edit, 1, VK_F13, {}, 0, true}, // retired accelerator
    {Menu::edit, 0, VK_F15, "edit.undo"},
    {Menu::edit, 1, VK_F14, "edit.redo", 1},
    {Menu::none, 0, VK_F15, {}, 0, true},
    {Menu::none, 1, VK_F14, {}, 0, true},
};

HWND handle(PlatformWindow& window) {
  const auto surface = window.native_surface();
  const auto* win = std::get_if<Win32SurfaceHandle>(&surface);
  return win ? static_cast<HWND>(win->hwnd) : nullptr;
}

NativeMenuModel model(Menu menu) {
  if (menu == Menu::none) return {};
  const bool edit = menu == Menu::edit;
  const UINT first = edit ? VK_F15 : VK_F13;
  // Match this thread's keyboard state without modifying it.
  const KeyboardModifiers mods{.shift = GetKeyState(VK_SHIFT) < 0,
                               .control = GetKeyState(VK_CONTROL) < 0,
                               .alt = GetKeyState(VK_MENU) < 0};
  return {.items = {NativeMenuItem{
      .kind = NativeMenuItemKind::submenu, .title = edit ? "Edit" : "File",
      .children = {
          {.title = edit ? "Undo" : "Open", .action_name = edit ? "edit.undo" : "file.open",
           .accelerator = NativeMenuAccelerator{.key_code = first, .modifiers = mods}},
          {.title = edit ? "Redo" : "Save", .action_name = edit ? "edit.redo" : "file.save",
           .accelerator = NativeMenuAccelerator{.key_code = VK_F14, .modifiers = mods}, .enabled = edit},
      }}}};
}

bool matches(HWND window, Menu menu) {
  const HMENU root = GetMenu(window);
  if (menu == Menu::none) return !root;
  if (!root || GetMenuItemCount(root) != 1) return false;
  wchar_t title[16]{};
  if (!GetMenuStringW(root, 0, title, 16, MF_BYPOSITION) ||
      std::wstring_view(title) != (menu == Menu::edit ? L"Edit" : L"File")) return false;
  const HMENU popup = GetSubMenu(root, 0);
  if (!popup || GetMenuItemCount(popup) != 2) return false;
  const UINT state = GetMenuState(popup, 1, MF_BYPOSITION);
  return state != UINT(-1) && bool(state & (MF_DISABLED | MF_GRAYED)) == (menu == Menu::file);
}

struct Probe {
  PlatformApplication& app;
  HWND windows[2]{};
  std::size_t index = 0;
  int result = 4; // early return or timeout
  bool command = false;
  bool pressed = false;

  bool queue() {
    const auto& step = steps[index];
    if (!index || step.menu != steps[index - 1].menu) {
      const auto installed = app.install_native_menu(model(step.menu));
      if (!installed.supported || installed.backend != "win32" ||
          installed.registered_accelerator_count != (step.menu == Menu::none ? 0u : 2u) ||
          !matches(windows[0], step.menu) || !matches(windows[1], step.menu)) return false;
    }
    command = pressed = false;
    const HWND target = windows[step.window];
    return PostMessageW(target, WM_KEYDOWN, step.key, 1) &&
           PostMessageW(target, WM_KEYUP, step.key, static_cast<LPARAM>(0xc0000001u));
  }

  void stop(int code) {
    result = code;
    app.quit();
  }

  void observe(unsigned window, const PlatformEvent& event) {
    if (index == std::size(steps)) return;
    const auto& step = steps[index];
    if (const auto* action = std::get_if<NativeMenuCommand>(&event)) {
      if (step.action.empty() || command || step.window != window ||
          action->source != NativeMenuCommandSource::accelerator ||
          action->action_name != step.action ||
          action->command_id != GetMenuItemID(GetSubMenu(GetMenu(windows[window]), 0), step.position))
        return stop(5);
      command = true;
    }
    const auto* key = std::get_if<KeyboardKey>(&event);
    if (!key || key->key_code < VK_F13 || key->key_code > VK_F15) return;
    if (step.window != window || step.key != key->key_code) return stop(6);
    if (key->action == KeyAction::pressed) {
      if (pressed || !step.action.empty()) return stop(7);
      pressed = true;
      return;
    }
    // The key-up is an ordered barrier, including for negative expectations.
    if (command != !step.action.empty() || (step.ordinary_key && !pressed)) return stop(8);
    if (++index == std::size(steps)) return stop(0);
    if (!queue()) stop(9);
  }
};

void CALLBACK timeout(HWND, UINT, UINT_PTR, DWORD) { PostQuitMessage(1); }
} // namespace

int main() {
  auto app = cgpui::create_platform_application();
  if (!app) return 1;
  Probe probe{**app};
  auto a = (*app)->create_window({.title = "Menu A", .size = {320, 200}},
                                 [&](const auto& e) { probe.observe(0, e); });
  if (!a) return 2;
  auto b = (*app)->create_child_window({.title = "Menu B", .size = {320, 200}}, **a,
                                       [&](const auto& e) { probe.observe(1, e); });
  if (!b) return 2;
  probe.windows[0] = handle(**a);
  probe.windows[1] = handle(**b);
  if (!probe.windows[0] || !probe.windows[1] || probe.windows[0] == probe.windows[1]) return 3;
  if (!probe.queue()) return 3;
  const auto deadline = SetTimer(nullptr, 0, 5000, timeout);
  if (!deadline) return 3;
  const int status = (*app)->run();
  KillTimer(nullptr, deadline);
  if (status || probe.result)
    std::fprintf(stderr, "menu integration: step=%zu status=%d result=%d\n", probe.index, status, probe.result);
  return status ? status : probe.result;
}
