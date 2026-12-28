#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("tests/renderer/win32_screen_sample_support.hpp", 70,
        {"ScreenReadError", "read_screen_sample(", "CLR_INVALID", "matches_screen_sample("},
        {"CreateWindow", "Sleep(", "GetTickCount64(", "cgpui/renderer/", "Win32DesktopTestLease"});
  check("tests/renderer/win32_composition_screen_support.hpp", 135,
        {"win32_screen_sample_support.hpp", "read_screen_sample(point, GetDC, GetPixel, ReleaseDC)",
         "matches_screen_sample(seen, expected)", "return matched;"},
        {"GetRValue(", "GetGValue(", "GetBValue(", "CLR_INVALID", "struct ScreenColor"});
  check("tests/renderer/win32_screen_sample_test.cpp", 100,
        {"win32_screen_sample_support.hpp", "FakeScreen", "CLR_INVALID", "RGB(255, 255, 255)"},
        {"win32_composition_screen_support.hpp", "CreateWindow", "GetDC(nullptr);", "GetPixel(", "Sleep("});
  const auto manifest = check("tests/renderer/mcpp.toml", 320, {"win32_screen_sample_test.cpp"});
  const auto begin = manifest.find("[target.'cfg(os = \"windows\")'.test]");
  const auto entry = manifest.find("win32_screen_sample_test.cpp");
  if (begin == std::string::npos || entry <= begin || entry >= manifest.find("\n[", begin)) return 2;
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
