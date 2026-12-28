// The harness alone controls a private server. This probe observes real
// subscription events and never opens a playback stream.
#include <iostream>

#if defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/pulse.hpp"
#include "private_pulse.hpp"

#include <algorithm>
#include <chrono>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

enum class Stage { initial, removed, restored, offline };

bool matches(const std::vector<OutputDevice>& list, Stage stage) {
  if (std::ranges::count(list, "cgpui_a", &OutputDevice::id) != 1) return false;
  if (stage == Stage::removed) return list.size() == 1;
  auto b = std::ranges::find(list, "cgpui_b", &OutputDevice::id);
  if (list.size() != 2 || b == list.end() || b->label.empty()) return false;
  return (b->label == "CGPUI_Restored_B") == (stage == Stage::restored);
}

bool observe(OutputWatch& watch, Stage stage) {
  const auto deadline = Clock::now() + 10s;
  for (unsigned i = 0; i < 32; ++i) {
    const auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now());
    if (left <= 0ms) return false;
    const auto event = watch.wait(left);
    if (Clock::now() > deadline) return false;
    if (!event) return stage == Stage::offline && event.error() == Error::unavailable;
    if (!*event) return false;
    // Shutdown may first emit changes. Do not reconnect after the stop.
    if (stage == Stage::offline) continue;
    const auto list = pulse_devices();
    if (!list || Clock::now() > deadline) return false;
    if (matches(*list, stage)) return true;
  }
  return false;
}

bool quiet(OutputWatch& watch) {
  // Drain trailing events before allowing the next transition. A watcher
  // that unconditionally reports change cannot pass this probe.
  for (int i = 0; i < 16; ++i) {
    const auto event = watch.wait(50ms);
    if (!event) return false;
    if (!*event) return true;
  }
  return false;
}

bool exercise() {
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "watch.failed " << #__VA_ARGS__ << '\n'; return false; } } while (false)
  auto opened = watch_pulse_devices();
  CHECK(opened && *opened);
  auto& watch = **opened;
  const auto list = pulse_devices();
  CHECK(list && matches(*list, Stage::initial));
  std::cout << "watch.ready" << std::endl;
  CHECK(private_pulse::acknowledge('U'));
  CHECK(observe(watch, Stage::removed));
  CHECK(quiet(watch));
  std::cout << "watch.removed" << std::endl;
  CHECK(observe(watch, Stage::restored));
  CHECK(quiet(watch));
  std::cout << "watch.restored" << std::endl;
  CHECK(observe(watch, Stage::offline));
  CHECK(watch.wait(0ms) == std::unexpected(Error::unavailable));
  return true;
#undef CHECK
}
} // namespace
#endif

int main() {
#if defined(__linux__) && !defined(__ANDROID__)
  if (private_pulse::env("CGPUI_TEST_PRIVATE_PULSE") != "1" || !private_pulse::socket_ready()) {
    std::cerr << "Requires CGPUI_TEST_PRIVATE_PULSE=1 and a private test socket\n";
    return 2;
  }
  if (!exercise()) return 1;
  std::cout << "watch.ok virtual=1 service=unavailable hotplug=untested" << std::endl;
  return 0;
#else
  std::cerr << "Private PulseAudio notification test requires Linux\n";
  return 2;
#endif
}
