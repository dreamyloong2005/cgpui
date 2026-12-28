#include <iostream>

#ifdef _WIN32
#include "cycle_session.hpp"

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

using cycle_session::sample;

bool output_cycle() {
  auto device = open_xaudio({.duration = 6s, .sample_rate = 48000, .channels = 2});
  if (!device || !*device || !(**device).gain(0)) return false;
  for (int i = 0; i < 5; ++i)
    if (!(**device).submit(std::vector<std::int16_t>(3840, 0))) return false;
  if (!(**device).running(true)) return false;
  const auto deadline = Clock::now() + 5s;
  do {
    const auto state = (**device).status();
    if (!state) return false;
    if (state->played) return state->queued && state->submitted == 9600;
    std::this_thread::sleep_for(2ms);
  } while (Clock::now() < deadline);
  return false;
}

bool cycle(std::string_view mode, const std::filesystem::path& file, int iteration) {
  cycle_video::Observation video;
  if (mode == "session" || mode == "paused")
    return cycle_session::once(file, video, mode == "paused") && video.report(iteration, true);
  // Each control recreates its worker every cycle, just like the full path.
  bool ok = false;
  std::jthread worker([&] {
    ok = mode == "output" ? output_cycle() : cycle_video::decode(file, mode == "decode-held", video);
  });
  worker.join();
  return ok && (mode == "output" || video.report(iteration, false));
}

bool exercise(const std::filesystem::path& directory) {
  const char* selected = std::getenv("CGPUI_MEDIA_CYCLE_MODE");
  const std::string_view mode = selected ? selected : "session";
  if (mode != "session" && mode != "paused" && mode != "decode" && mode != "decode-held" && mode != "output")
    return false;
  std::cout << "media.cycles mode=" << mode << " count=100\n";
  const auto file = directory / "sync.avi";
  if (!sample(0, 0)) return false;
  for (int i = 1; i <= 100; ++i) {
    if (!cycle(mode, file, i)) {
      std::cerr << "media.cycles failed iteration=" << i << '\n';
      return false;
    }
    // The worker has joined, including backend destruction.
    if (i == 1 || !(i % 10)) {
      // Keep comparable post-join samples, not an assertion on absolute
      // working-set size. The system can retain codecs and worker pools.
      std::this_thread::sleep_for(100ms);
      if (!sample(i)) return false;
    }
  }
  std::this_thread::sleep_for(2900ms);
  if (!sample(100, 3000)) return false;
  // Optional diagnostic only, after all natural measurements. Never
  // optimize a host application's heaps or count this as normal recovery.
  const auto* trim = std::getenv("CGPUI_MEDIA_CYCLE_TRIM");
  if (!trim || std::string_view(trim) != "1") return true;
  HEAP_OPTIMIZE_RESOURCES_INFORMATION opt{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION, 0};
  if (!HeapSetInformation(GetProcessHeap(), HeapOptimizeResources, &opt, sizeof(opt))) return false;
  std::cout << "media.cycles intervention=optimize_test_process_default_heap\n";
  return sample(100, 3000, true);
}
} // namespace
#endif

int main() {
#ifdef _WIN32
  const auto enabled = [](const char* key) {
    const auto* value = std::getenv(key);
    return value && std::string_view(value) == "1";
  };
  const auto* root = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
  if (enabled("CGPUI_TEST_AUDIO") && enabled("CGPUI_TEST_MEDIA_CYCLES") && root && *root)
    return exercise(root) ? 0 : 1;
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1, CGPUI_TEST_MEDIA_CYCLES=1 and CGPUI_MEDIA_FIXTURE\n";
#else
  std::cout << "SKIP: playback cycle probe requires Windows\n";
#endif
  return 0;
}
