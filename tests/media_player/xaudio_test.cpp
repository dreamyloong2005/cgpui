#include "cgpui/media/xaudio.hpp"

#include <iostream>

#ifdef _WIN32
#include <chrono>
#include <cstdlib>
#include <limits>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise() {
  constexpr Format format{.sample_rate = 48'000, .channels = 2};
  constexpr std::size_t packet_frames = 9600;
  static_assert(output_slots == 8);
  // Both source gain and PCM are zero for the entire device test.
  const std::vector<std::int16_t> silence(packet_frames * format.channels, 0);
  auto result = open_xaudio(format);
  CHECK(result && *result);
  auto& output = **result;
  CHECK(output.gain(0));
  CHECK(!output.gain(std::numeric_limits<float>::quiet_NaN()));
  CHECK(!output.submit({}) && !output.submit({0}));
  CHECK(!output.submit(std::vector<std::int16_t>(output_block_bytes / 2 + 2)));
  const auto initial = output.status();
  CHECK(initial && !initial->queued && !initial->submitted && !initial->played);
  for (std::size_t i = 0; i < output_slots; ++i) CHECK(output.submit(silence));
  CHECK(output.submit(silence) == std::unexpected(Error::limit));
  std::this_thread::sleep_for(50ms);
  const auto full = output.status();
  CHECK(full && full->queued == output_slots && full->submitted == output_slots * packet_frames);
  CHECK(!full->played);

  const auto wait = [&](auto condition) {
    const auto until = Clock::now() + 5s;
    std::uint64_t last = 0;
    do {
      const auto s = output.status();
      CHECK(s && s->played >= last && s->played <= s->submitted && s->queued <= output_slots);
      if (condition(*s)) return true;
      last = s->played;
      std::this_thread::sleep_for(5ms);
    } while (Clock::now() < until);
    return false;
  };
  CHECK(output.running(true));
  CHECK(wait([](OutputStatus s) { return s.played > 0 && s.queued < output_slots; }));
  CHECK(output.running(false));
  std::this_thread::sleep_for(50ms); // Allow an in-flight processing pass to finish.
  const auto paused = output.status();
  CHECK(paused && paused->played > 0 && paused->queued > 0 && paused->submitted == full->submitted);
  std::this_thread::sleep_for(100ms);
  const auto still = output.status();
  CHECK(still && still->played == paused->played && still->queued == paused->queued);
  CHECK(output.submit(silence)); // Reuse a slot released by OnBufferEnd.
  CHECK(output.running(true));
  CHECK(wait([](OutputStatus s) { return s.queued == 0 && s.played == s.submitted; }));
  const auto drained = output.status();
  CHECK(drained && drained->played == (output_slots + 1) * packet_frames);

  // Discard live data; the new source must be stopped with a fresh clock.
  CHECK(output.submit(std::vector<std::int16_t>(output_block_bytes / 2, 0)));
  CHECK(output.reset());
  const auto fresh = output.status();
  CHECK(fresh && !fresh->played && !fresh->submitted && !fresh->queued);
  CHECK(output.gain(0) && output.submit(silence) && output.submit(silence));
  std::this_thread::sleep_for(50ms);
  const auto stopped = output.status();
  CHECK(stopped && stopped->queued == 2 && stopped->submitted == 2 * packet_frames && !stopped->played);
  CHECK(output.running(true));
  CHECK(wait([](OutputStatus s) { return s.played != 0; }));
  const auto partial = output.status();
  CHECK(partial && partial->queued && partial->played < partial->submitted);
  result->reset(); // Destroy the voice with callbacks and PCM still outstanding.
  std::cout << "XAudio2 default endpoint: muted, " << drained->played
            << " frames consumed; pause, resume, reset and partial close passed.\n";
  return true;
}
#undef CHECK
} // namespace
#endif

int main() {
#ifdef _WIN32
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (!enabled || std::string_view(enabled) != "1") {
    std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 for the muted XAudio2 device test\n";
    return 0;
  }
  bool ok = false;
  std::jthread worker([&] { ok = exercise(); });
  worker.join();
  return ok ? 0 : 1;
#else
  std::cout << "SKIP: XAudio2 requires Windows\n";
  return 0;
#endif
}
