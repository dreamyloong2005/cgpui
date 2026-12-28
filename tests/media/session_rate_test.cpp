#include "cgpui/media/session.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <limits>
#include <semaphore>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool until(auto ready) {
  const auto timeout = Clock::now() + 5s;
  do {
    if (ready()) return true;
    std::this_thread::sleep_for(1ms);
  } while (Clock::now() < timeout);
  return false;
}

struct Clip final : Decoder {
  explicit Clip(bool sound) : audio(sound), index(sound ? 0 : 1) {}
  bool audio;
  int index;
  Time start{};
  Format format() const override { return audio ? Format{20s, 8000, 1, 1, 1} : Format{20s, 0, 0, 1, 1}; }
  Result<void> seek(Time at, std::stop_token) override {
    start = at;
    index = audio ? 0 : 1;
    return {};
  }
  Result<Sample> next(std::stop_token) override {
    switch (index++) {
      case 0: return Sample{AudioBlock{start, std::vector<std::int16_t>(960, 1)}};
      case 1: return Sample{VideoFrame{start, 20s - start, {1, 2, 3, 255}}};
      default: return Sample{End{}};
    }
  }
};

struct Probe {
  std::atomic<float> applied{};
  std::atomic<unsigned> played{};
  std::atomic<bool> block{}, lost{};
  std::binary_semaphore entered{0}, resume{0};
};

struct Device final : AudioOutput {
  Device(Probe& probe, bool variable) : p(probe), adjustable(variable) {}
  Probe& p;
  bool adjustable, enabled = false;
  OutputStatus buffers;
  bool supports_rate() const override { return adjustable || AudioOutput::supports_rate(); }
  Result<void> rate(float speed) override {
    if (!adjustable) return AudioOutput::rate(speed);
    if (p.lost) return std::unexpected(Error::unavailable);
    p.applied = speed;
    return {};
  }
  Result<void> reset() override { enabled = false; buffers = {}; p.applied = 0; p.played = 0; return {}; }
  Result<void> running(bool run) override { enabled = run; return {}; }
  Result<void> gain(float) override { return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    ++buffers.queued;
    buffers.submitted += pcm.size();
    return {};
  }
  Result<OutputStatus> status() override {
    if (p.block.exchange(false)) {
      p.entered.release();
      if (!p.resume.try_acquire_for(5s)) return std::unexpected(Error::decode);
    }
    if (enabled) buffers.played = p.played;
    if (buffers.played == buffers.submitted) buffers.queued = 0;
    return buffers;
  }
};

// Bound both transitions by owner calls, not by an assumed worker polling period.
bool wall(MediaSession& s, Probe* gate = nullptr) {
  const auto before = s.status();
  const auto begin = Clock::now();
  CHECK(s.play() && until([&] { return s.status().phase == Phase::playing; }));
  const auto playing = Clock::now();
  if (gate) {
    gate->block = true;
    CHECK(gate->entered.try_acquire_for(5s));
  }
  std::this_thread::sleep_for(100ms);
  const auto stopping = Clock::now();
  if (gate) CHECK(s.set_rate(2)); // The blocked interval still belongs to the old speed.
  CHECK(s.pause());
  if (gate) gate->resume.release();
  CHECK(until([&] { return s.status().phase == Phase::paused; }));
  const auto delta = s.status().position - before.position;
  CHECK(delta + 1ms >= (stopping - playing) * before.rate);
  CHECK(delta <= (Clock::now() - begin) * before.rate + 1ms);
  return true;
}

bool silent() {
  MediaSession s([](const auto&, auto) { return std::make_unique<Clip>(false); }, {});
  CHECK(s.status().rate == 1 && !s.status().rate_supported && !s.set_rate(1));
  for (float bad : {0.49F, 2.01F, std::numeric_limits<float>::infinity(),
                    std::numeric_limits<float>::quiet_NaN()})
    CHECK(!s.set_rate(bad) && s.status().rate == 1);
  CHECK(s.set_rate(0.5F) && s.status().rate == 0.5F);
  s.open("silent");
  const auto id = s.status().source;
  CHECK(id && until([&] { return s.status().phase == Phase::paused; }));
  CHECK(s.status().rate_supported && wall(s) && s.set_rate(2) && wall(s));
  CHECK(s.seek(3s) && until([&] { return s.status().phase == Phase::paused; }));
  CHECK(s.status().source == id && s.status().rate == 2 && s.status().position == 3s);
  s.close();
  CHECK(!s.status().source && s.status().rate == 2);
  s.open("silent");
  CHECK(s.status().source > id && until([&] { return s.status().phase == Phase::paused; }));
  return s.status().rate == 2;
}

bool sound(bool variable) {
  Probe p;
  MediaSession s([](const auto&, auto) { return std::make_unique<Clip>(true); },
                 [&](Format) { return std::make_unique<Device>(p, variable); });
  s.open("sound", true);
  CHECK(until([&] { return s.status().phase == Phase::playing; }));
  CHECK(s.status().rate_supported == variable && s.set_rate(2) && s.status().rate == 2);
  if (variable) {
    CHECK(until([&] { return p.applied == 2; }));
    p.played = 320;
    CHECK(until([&] { return s.status().metrics.played == 320; }));
    CHECK(s.status().position == 40ms && s.set_rate(0.5F));
    CHECK(until([&] { return p.applied == 0.5F; }) && s.pause());
    CHECK(until([&] { return s.status().phase == Phase::paused; }) && s.status().position == 40ms);
    CHECK(s.seek(1s) && until([&] { return s.status().phase == Phase::paused; }));
    CHECK(s.status().position == 1s && p.applied == 0.5F && s.play());
    p.played = 960;
    CHECK(until([&] { return s.status().position > 1120ms; }) && s.pause());
    CHECK(until([&] { return s.status().phase == Phase::paused; }) && wall(s, &p));
    CHECK(s.status().metrics.played == 960 && p.applied == 2);
    p.lost = true;
    CHECK(s.set_rate(1.25F));
  }
  CHECK(until([&] { return s.status().phase == Phase::failed; }));
  CHECK(!s.status().wants_play && s.status().error == (variable ? Error::unavailable : Error::unsupported));
  return true;
}
} // namespace

int main() {
  return silent() && sound(false) && sound(true) ? 0 : 1;
}
