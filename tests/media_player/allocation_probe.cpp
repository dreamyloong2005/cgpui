// Dedicated Windows EXE. Never link the replacement operators into a
// library, interactive player, ordinary cycle test or other probe.
#include <iostream>

#if defined(_WIN32) && defined(_M_X64)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "cycle_session.hpp"
#include "cycle_allocations.hpp"

namespace {
using namespace std::chrono_literals;
namespace trace = cycle_allocations;

bool control(bool stacks) {
  if (!trace::start(stacks)) return false;
  // Test the exact threshold, array/sized deletion, and a cross-thread
  // release. Direct calls avoid allocation elision of new-expressions.
  auto* below_threshold = ::operator new(131071);
  bool ok = trace::checkpoint(0);
  auto* first = ::operator new(131072);
  auto* second = ::operator new[](131073);
  ok = trace::checkpoint(1, 2) && ok;
  std::thread([second] { ::operator delete[](second); }).join();
  ok = trace::checkpoint(2, 1) && ok;
  ::operator delete(first, std::size_t{131072});
  ::operator delete(below_threshold);
  ok = trace::checkpoint(3) && ok;
  return trace::finish() && ok;
}

bool measure(const std::filesystem::path& file, bool paused) {
  if (!cycle_session::sample(0, 0)) return false;
  for (int i = 1; i <= 100; ++i) {
    cycle_video::Observation video;
    if (!cycle_session::once(file, video, paused) || !video.report(i, true) || !trace::checkpoint(i))
      return false;
    if (i == 1 || i % 10 == 0) {
      std::this_thread::sleep_for(100ms);
      if (!cycle_session::sample(i)) return false;
    }
  }
  std::this_thread::sleep_for(2900ms);
  return cycle_session::sample(100, 3000);
}
} // namespace
#endif

int main(int argc, char** argv) {
#if defined(_WIN32) && defined(_M_X64)
  const std::string_view mode = argc == 3 ? argv[1] : "";
  const std::string_view type = argc == 3 ? argv[2] : "";
  if ((mode != "check" && mode != "paused" && mode != "session") ||
      (type != "counts" && type != "stacks")) {
    std::cerr << "Usage: lab_media_allocations check|paused|session counts|stacks\n";
    return 2;
  }
  if (mode == "check") return control(type == "stacks") ? 0 : 1;
  const auto enabled = [](const char* name) {
    const auto* value = std::getenv(name);
    return value && std::string_view(value) == "1";
  };
  const auto* dir = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
  if (!enabled("CGPUI_TEST_AUDIO") || !enabled("CGPUI_TEST_MEDIA_CYCLES") || !dir || !*dir) {
    std::cerr << "Set CGPUI_TEST_AUDIO=1, CGPUI_TEST_MEDIA_CYCLES=1 and CGPUI_MEDIA_FIXTURE\n";
    return 2;
  }
  const auto file = std::filesystem::path(dir) / "sync.avi";
  std::cout << "media.alloc mode=" << mode << " muted=1 count=100\n";
  if (!trace::start(type == "stacks")) return 1;
  const bool ok = measure(file, mode == "paused");
  return trace::finish() && ok ? 0 : 1;
#else
  std::cerr << "lab_media_allocations requires Windows x64\n";
  return 2;
#endif
}
