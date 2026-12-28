#include "cgpui/media/session.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Clip final : Decoder {
  bool sent = false;
  Format format() const override { return Format{40ms, 8000, 1}; }
  Result<void> seek(Time, std::stop_token) override { return std::unexpected(Error::seek); }
  Result<Sample> next(std::stop_token) override {
    if (sent) return Sample{End{}};
    sent = true;
    return Sample{AudioBlock{0s, std::vector<std::int16_t>(320)}};
  }
};

struct Probe {
  std::binary_semaphore entered{0}, resume{0};
  std::atomic<bool> block_status{false};
  std::atomic<unsigned> opened{0};
  std::atomic<float> applied{1};

  bool wait() {
    entered.release();
    return resume.try_acquire_for(5s);
  }
};

struct Device final : AudioOutput {
  Device(Probe& probe, std::optional<Error> error, bool fixed)
      : p(probe), failure(error), normal_only(fixed) { ++p.opened; }
  Probe& p;
  std::optional<Error> failure;
  bool normal_only;
  OutputStatus buffers;

  bool supports_rate() const override { return !normal_only; }
  Result<void> rate(float value) override {
    if (normal_only) return AudioOutput::rate(value);
    if (value == 2) {
      if (!p.wait()) return std::unexpected(Error::decode);
      if (failure) return std::unexpected(*failure);
    }
    p.applied = value;
    return {};
  }
  Result<void> reset() override { buffers = {}; return {}; }
  Result<void> gain(float) override { return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    buffers.submitted += pcm.size();
    ++buffers.queued;
    return {};
  }
  Result<void> running(bool enabled) override {
    if (enabled) {
      buffers.played = buffers.submitted;
      buffers.queued = 0;
    }
    return {};
  }
  Result<OutputStatus> status() override {
    if (p.block_status.exchange(false) && !p.wait()) return std::unexpected(Error::decode);
    return buffers;
  }
};

bool settled(MediaSession& session, Phase phase) {
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  do {
    const auto state = session.status();
    if (state.phase == phase && !state.rate_pending) return true;
    if (state.error) return false;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < deadline);
  return false;
}

// An idle paused session must acknowledge a requested speed or report
// failure even when the owner never sends another playback command.
bool exercise(std::optional<Error> failure, bool supersede, bool block_status = false) {
  Probe p;
  MediaSession session([](const auto&, auto) { return std::make_unique<Clip>(); },
                       [&](Format) { return std::make_unique<Device>(p, failure, block_status); });
  session.open("paused");
  CHECK(settled(session, Phase::paused));
  const auto first = session.status();
  CHECK(first.rate == 1 && first.rate_supported == !block_status && first.metrics.submitted == 320);
  // Stop inside rate(), or just before it in status() on a fixed-speed
  // backend. No sleep or worker polling interval determines the ordering.
  p.block_status = block_status;
  CHECK(session.set_rate(2) && p.entered.try_acquire_for(5s));
  const auto pending = session.status();
  CHECK(pending.phase == Phase::paused && pending.rate == 2 && pending.rate_pending && !pending.error);
  CHECK(!session.set_rate(2) && session.status().rate_pending);
  if (supersede) {
    CHECK(session.set_rate(1));
    const auto current = session.status();
    CHECK(current.rate == 1 && current.rate_pending && current.generation == first.generation);
  }
  p.resume.release();
  const auto fatal = failure && (!supersede || *failure != Error::unsupported);
  CHECK(settled(session, fatal ? Phase::failed : Phase::paused));
  const auto final = session.status();
  CHECK(final.generation == first.generation && final.source == first.source && !final.wants_play);
  CHECK(!final.rate_pending && final.rate == (supersede ? 1 : 2) && p.opened == 1);
  if (fatal) {
    CHECK(final.error == failure && !session.play());
  } else {
    CHECK(!final.error && p.applied == final.rate && !final.metrics.played && final.metrics.submitted == 320);
    CHECK(session.play() && settled(session, Phase::ended));
    CHECK(session.status().metrics.played == 320 && !session.status().rate_pending);
    CHECK(session.set_rate(0.75F) && !session.status().rate_pending);
  }
  session.close();
  CHECK(session.status().phase == Phase::closed && !session.status().rate_pending);
  return true;
}
} // namespace

int main() {
  for (bool supersede : {false, true}) {
    if (!exercise({}, supersede) || !exercise(Error::unsupported, supersede) ||
        !exercise(Error::unavailable, supersede)) return 1;
  }
  return exercise(Error::unsupported, true, true) ? 0 : 1;
}
