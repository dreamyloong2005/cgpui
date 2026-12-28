#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("tests/platform/win32_native_menu_integration_test.cpp", 175,
        {"create_platform_application()", "create_child_window(", "install_native_menu(",
         "GetMenuItemID(", "GetMenuState(", "GetMenuStringW(", "(*app)->run()",
         "PostMessageW(target, WM_KEYDOWN", "PostMessageW(target, WM_KEYUP", "SetTimer(",
         "NativeMenuCommandSource::accelerator", "step.window != window", "step.ordinary_key"},
        {"WM_COMMAND", "SendInput(", "keybd_event(", "SetKeyboardState(", "SetForegroundWindow(",
         "SetWindowLongPtr", "TranslateAccelerator", "HWND_BROADCAST", "win32_internal.hpp"});
  const auto manifest = check("tests/platform/mcpp.toml", 240, {"win32_native_menu_integration_test.cpp"});
  const auto begin = manifest.find("[target.'cfg(os = \"windows\")'.test]");
  const auto entry = manifest.find("win32_native_menu_integration_test.cpp");
  if (begin == std::string::npos || entry <= begin || entry >= manifest.find("\n[", begin)) return 2;
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
