#include "cgpui/media/coreaudio.hpp"

#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
#include <cstdlib>
#include <limits>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "CoreAudio line " << __LINE__ << '\n'; return false; } } while (false)

bool exercise(Format format) {
  auto opened = open_coreaudio(format);
  CHECK(opened && *opened);
  auto& output = **opened;
  CHECK(output.supports_rate() && output.gain(0) && output.rate(0.5F));
  CHECK(!output.gain(std::numeric_limits<float>::quiet_NaN()) && !output.rate(0));
  CHECK(!output.submit({}) && !output.submit(std::vector<std::int16_t>(output_block_bytes / 2 + 2)));
  if (format.channels == 2) CHECK(!output.submit({1}));
  const auto count = format.sample_rate / 5;
  const std::vector<std::int16_t> silence(count * format.channels, 0);
  for (unsigned i = 0; i < output_slots; ++i) CHECK(output.submit(silence));
  CHECK(output.submit(silence) == std::unexpected(Error::limit));
  const auto full = output.status();
  CHECK(full && !full->played && full->queued == output_slots && full->submitted == output_slots * count);

  const auto wait = [&](auto ready) {
    const auto limit = Clock::now() + 6s;
    std::uint64_t previous = 0;
    do {
      const auto s = output.status();
      CHECK(s && s->played >= previous && s->played <= s->submitted && !s->output_starvations);
      CHECK((s->queued == 0) == (s->played == s->submitted));
      if (ready(*s)) return true;
      previous = s->played;
      std::this_thread::sleep_for(3ms);
    } while (Clock::now() < limit);
    return false;
  };
  CHECK(output.running(true));
  CHECK(wait([](OutputStatus s) { return s.queued < output_slots; }));
  CHECK(output.running(false));
  const auto paused = output.status();
  CHECK(paused && paused->queued && paused->played >= count && paused->submitted == full->submitted);
  std::this_thread::sleep_for(150ms);
  const auto stable = output.status();
  CHECK(stable && stable->played == paused->played && stable->queued == paused->queued);
  CHECK(output.submit(silence) && output.rate(2) && output.running(true));
  CHECK(wait([](OutputStatus s) { return !s.queued; }));
  const auto drained = output.status();
  CHECK(drained && drained->played == (output_slots + 1) * count);

  const auto restart = [&] {
    CHECK(output.rate(1) && output.gain(0));
    for (unsigned i = 0; i < output_slots; ++i) CHECK(output.submit(silence));
    CHECK(output.running(true) && wait([](OutputStatus s) { return s.played && s.queued; }));
    return true;
  };
  CHECK(output.reset() && restart() && output.reset());
  const auto empty = output.status();
  CHECK(empty && !empty->played && !empty->queued && !empty->submitted);
  CHECK(restart());
  opened->reset(); // Destroy while still rendering queued PCM.
  std::cout << "media.coreaudio muted=1 rate=" << format.sample_rate << " channels=" << format.channels
            << " played=" << drained->played << " pause=stable reset=ok partial_close=ok physical_sync=untested\n";
  return true;
}
} // namespace
#endif

int main() {
#if defined(__APPLE__) && TARGET_OS_OSX
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (enabled && std::string_view(enabled) == "1") {
    bool ok = false;
    std::jthread worker([&] {
      ok = exercise({.sample_rate = 44100, .channels = 1}) && exercise({.sample_rate = 48000, .channels = 2});
    });
    worker.join();
    return ok ? 0 : 1;
  }
#endif
  std::cout << "SKIP: macOS and CGPUI_TEST_AUDIO=1 required for muted CoreAudio playback\n";
  return 0;
}
