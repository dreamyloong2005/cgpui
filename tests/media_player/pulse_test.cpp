#include "cgpui/media/pulse.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>
#include <thread>

#ifdef __linux__
namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise() {
  CHECK(!open_pulse({}) && !open_pulse({1s, 8000, 3}));
  auto device = open_pulse({6s, 48000, 2});
  CHECK(device && *device);
  auto& out = **device;
  CHECK(out.gain(0) && !out.gain(-1) && !out.gain(std::numeric_limits<float>::infinity()));
  CHECK(!out.submit({}) && !out.submit({0}) && !out.submit(std::vector<std::int16_t>(output_block_bytes / 2 + 2)));
  CHECK(out.supports_rate() && !out.rate(0) && !out.rate(2.1F) && out.rate(1));
  constexpr std::size_t frames = 4800;
  const std::vector<std::int16_t> silent(frames * 2);
  for (std::size_t i = 0; i < output_slots; ++i) CHECK(out.submit(silent));
  CHECK(out.submit(silent) == std::unexpected(Error::limit));
  const auto full = out.status();
  CHECK(full && !full->played && full->submitted == frames * output_slots && full->queued == output_slots);
  const auto wait = [&](auto ready) {
    const auto end = Clock::now() + 5s;
    std::uint64_t last = 0;
    do {
      const auto status = out.status();
      CHECK(status && status->played >= last && status->played <= status->submitted && status->queued <= output_slots);
      if (ready(*status)) return true;
      last = status->played;
      std::this_thread::sleep_for(4ms);
    } while (Clock::now() < end);
    return false;
  };
  CHECK(full->output_starvations == 0 && out.running(true));
  // Leave the worker idle well beyond the 25 ms server queue with
  // 800 ms submitted locally. The client queue itself never ran out.
  std::this_thread::sleep_for(200ms);
  CHECK(wait([](auto s) { return s.played >= frames && s.queued < output_slots; }));
  const auto gap = out.status();
  CHECK(gap && gap->queued && gap->output_starvations && *gap->output_starvations);
  std::cout << "pulse.starved forced_poll_gap_ms=200 events=" << *gap->output_starvations << '\n';
  CHECK(out.running(false));
  const auto paused = out.status();
  CHECK(paused && paused->played && paused->queued);
  // Change gain on an all-zero stream with partially consumed PCM, then
  // remain paused longer than the backend's running stall deadline.
  CHECK(out.gain(0.5F) && out.gain(0));
  std::this_thread::sleep_for(3100ms);
  const auto still = out.status();
  CHECK(still && still->played == paused->played && still->queued == paused->queued);
  CHECK(out.submit(silent) && out.running(true));
  CHECK(wait([&](auto s) { return s.played > paused->played; }));
  CHECK(out.gain(0.25F) && out.gain(0));
  CHECK(wait([](auto s) { return !s.queued && s.played == (output_slots + 1) * frames; }));
  CHECK(out.submit(std::vector<std::int16_t>(output_block_bytes / 2)) && out.reset());
  const auto fresh = out.status();
  CHECK(fresh && !fresh->played && !fresh->submitted && !fresh->queued && fresh->output_starvations == 0);
  for (float ratio : {0.5F, 1.0F, 2.0F}) {
    CHECK(out.reset() && out.rate(ratio));
    for (int i = 0; i < 8; ++i) CHECK(out.submit(silent));
    CHECK(out.running(true) && wait([](auto s) { return s.played > frames; }));
    const auto base = out.status();
    CHECK(base && base->played < 2 * frames);
    const auto start = Clock::now();
    CHECK(wait([](auto s) { return s.played >= 7 * frames; }));
    const auto end = out.status();
    const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
    CHECK(end && seconds > 0);
    const double measured = (end->played - base->played) / (48000 * seconds);
    std::cout << "pulse.rate requested=" << ratio << " measured=" << measured << " wall_ms=" << seconds * 1000
              << " played=" << end->played << " start=" << base->played << std::endl;
    CHECK(measured > ratio * 0.8 && measured < ratio * 1.2);
  }
  return true;
}
} // namespace
#endif

int main() {
#ifdef __linux__
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (enabled && std::string_view(enabled) == "1") return exercise() ? 0 : 1;
#endif
  std::cout << "SKIP: Linux and CGPUI_TEST_AUDIO=1 required for muted PulseAudio output\n";
  return 0;
}
