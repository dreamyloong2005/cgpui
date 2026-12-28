#include <cstdio>

#if defined(_WIN32)
#include "vulkan_damage_benchmark_test_support.hpp"
#include "../support/win32_desktop_test_support.hpp"

#include <exception>
#include <string_view>

int main(int argc, char** argv) try {
  using namespace cgpui_test;
  const bool mixed = argc == 3 && std::string_view(argv[2]) == "mixed";
  const std::string_view mode = argc == 2 || mixed ? argv[1] : "";
  const bool plain = mode == "plain-full" || mode == "plain-partial";
  if (!plain && mode != "verify" && mode != "full" && mode != "partial") {
    std::fputs("usage: lab_vulkan_damage verify|full|partial|plain-full|plain-partial [mixed]\n", stderr);
    return 2;
  }
  const auto dpi = DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2;
  if (!SetProcessDpiAwarenessContext(dpi) &&
      !AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(), dpi)) {
    std::fputs("Per-monitor V2 awareness required for fixed device pixels\n", stderr);
    return 5;
  }
  // Keep ownership across both verification windows. Their leases are
  // recursive acquisitions on this thread, never waits for another process.
  Win32DesktopTestLease desktop{DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
  const int result = mode == "verify" ? verify_damage_workload(mixed) :
      plain ? measure_plain_damage_workload(mode == "plain-partial", mixed) :
              measure_damage_workload(mode == "partial", mixed);
  if (result) std::fprintf(stderr, "Vulkan damage probe failed: %s stage=%d\n", argv[1], result);
  if (std::fflush(stdout) || std::ferror(stdout)) return 3;
  return result;
} catch (const std::exception& error) {
  std::fprintf(stderr, "Vulkan damage probe: %s\n", error.what());
  return 4;
}
#else
int main() {
  std::fputs("lab_vulkan_damage requires native Windows Vulkan; no benchmark run\n", stderr);
  return 2;
}
#endif
