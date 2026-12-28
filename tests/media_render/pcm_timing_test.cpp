#include "pcm_internal.hpp"
#include "progress_internal.hpp"

#include <array>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using coreaudio::Pcm;
using coreaudio::Progress;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "PCM timing line " << __LINE__ << '\n'; return false; } } while (false)

bool boundaries() {
  constexpr Format source{.sample_rate = 48000, .channels = 1};
  Pcm whole, split;
  CHECK(whole.configure(source, 32000) && split.configure(source, 32000));
  CHECK(whole.submit({100, 200, 300}) && split.submit({100}));
  std::array<float, 2> expected{}, actual{};
  whole.render(expected.data(), nullptr, 2);
  CHECK(expected == std::array<float, 2>{100 / 32768.0F, 250 / 32768.0F});
  split.render(actual.data(), nullptr, 1);
  CHECK(split.status().played == 1 && !split.status().queued);
  split.render(nullptr, nullptr, 0);
  CHECK(split.submit({200, 300}));
  split.render(actual.data() + 1, nullptr, 1);
  CHECK(actual == expected && split.status().played == 3 && !split.status().queued);

  // Actually missing an output frame breaks continuity. The first sample
  // after silence must not interpolate from a stale fractional position.
  CHECK(split.submit({100}));
  split.render(actual.data(), nullptr, 2);
  CHECK(actual[1] == 0 && split.status().played == 4);
  CHECK(split.submit({200, 300}));
  split.render(actual.data(), nullptr, 1);
  CHECK(actual[0] == 200 / 32768.0F && split.status().played == 5);
  split.reset();
  CHECK(split.submit({400, 500}));
  split.render(actual.data(), nullptr, 1);
  CHECK(actual[0] == 400 / 32768.0F && split.status().played == 1);

  // At 2.5 source frames per output the first packet is too short for
  // even the integer advance. Do not charge the deficit to the refill.
  CHECK(split.configure(source, 19200) && split.submit({100}));
  split.render(actual.data(), nullptr, 1);
  CHECK(split.submit({200, 300, 400}));
  split.render(actual.data(), nullptr, 1);
  CHECK(actual[0] == 200 / 32768.0F && split.status().played == 3);
  return true;
}

bool stalls() {
  Progress progress;
  const Progress::TimePoint t{};
  progress.observe({}, t);
  CHECK(!progress.stalled(t + 5s));
  progress.observe({0, 4, 1}, t + 5s);
  CHECK(!progress.stalled(t + 5s));
  progress.observe({0, 8, 2}, t + 7s); // More data does not count as playback.
  CHECK(!progress.stalled(t + 7999ms) && progress.stalled(t + 8s));
  progress = {}; // A new run after pause does not inherit an old deadline.
  progress.observe({0, 8, 2}, t + 20s);
  CHECK(!progress.stalled(t + 20s));
  progress.observe({1, 8, 2}, t + 22s);
  CHECK(!progress.stalled(t + 24s) && progress.stalled(t + 25s));
  progress.observe({8, 8, 0}, t + 26s);
  CHECK(!progress.stalled(t + 60s));
  progress.observe({8, 9, 1}, t + 60s);
  CHECK(!progress.stalled(t + 62s) && progress.stalled(t + 63s));
  return true;
}
} // namespace

int main() {
  if (!boundaries() || !stalls()) return 1;
  std::cout << "PCM timing: split packets, underrun, reset and queued timeout OK (no device)\n";
}
