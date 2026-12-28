#pragma once

#include "cgpui/media/session.hpp"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <utility>

namespace long_probe {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

// Windowed diagnostics, not an alternate playback clock. Separate time
// spent in status() from gaps between calls; both can delay a refill.
struct PacingWindow {
  std::uint64_t polls = 0, advances = 0, slow_polls = 0, late_polls = 0, failed = 0;
  Time max_poll{}, max_gap{}, max_cursor_gap{};
};

class Pacing {
 public:
  void start(Clock::time_point now) {
    last_poll_ = last_advance_ = now;
  }

  void record(Clock::time_point begin, Clock::time_point end, std::optional<std::uint64_t> played) {
    const auto gap = std::chrono::duration_cast<Time>(begin - last_poll_);
    const auto cost = std::chrono::duration_cast<Time>(end - begin);
    const auto cursor = std::chrono::duration_cast<Time>(end - last_advance_);
    last_poll_ = end;
    const bool advanced = played && *played != played_;
    if (advanced) last_advance_ = end;
    if (played) played_ = *played;
    std::lock_guard lock(mutex_);
    ++window_.polls;
    window_.failed += !played;
    window_.advances += advanced;
    window_.slow_polls += cost >= 25ms;
    window_.late_polls += gap >= 25ms;
    window_.max_poll = std::max(window_.max_poll, cost);
    window_.max_gap = std::max(window_.max_gap, gap);
    window_.max_cursor_gap = std::max(window_.max_cursor_gap, cursor);
  }

  PacingWindow take() {
    std::lock_guard lock(mutex_);
    return std::exchange(window_, {});
  }

 private:
  Clock::time_point last_poll_{}, last_advance_{}; // Worker only, survive take().
  std::uint64_t played_ = 0;
  std::mutex mutex_;
  PacingWindow window_;
};

class MeasuredOutput final : public AudioOutput {
 public:
  MeasuredOutput(std::unique_ptr<AudioOutput> device, Pacing& pacing)
      : device_(std::move(device)), pacing_(pacing) {}
  Result<void> reset() override {
    running_ = false;
    return device_->reset();
  }
  Result<void> submit(std::vector<std::int16_t> pcm) override { return device_->submit(std::move(pcm)); }
  Result<void> gain(float volume) override { return device_->gain(volume); }
  bool supports_rate() const override { return device_->supports_rate(); }
  Result<void> rate(float multiplier) override { return device_->rate(multiplier); }
  Result<void> running(bool enable) override {
    auto result = device_->running(enable);
    if (result) {
      if (enable && !running_) pacing_.start(Clock::now());
      running_ = enable;
    }
    return result;
  }
  Result<OutputStatus> status() override {
    if (!running_) return device_->status();
    const auto begin = Clock::now();
    auto result = device_->status();
    pacing_.record(begin, Clock::now(), result ? std::optional{result->played} : std::nullopt);
    return result;
  }

 private:
  std::unique_ptr<AudioOutput> device_;
  Pacing& pacing_;
  bool running_ = false;
};

inline OpenOutput measured(OpenOutput open, Pacing& pacing) {
  return [open = std::move(open), &pacing](Format f) -> Result<std::unique_ptr<AudioOutput>> {
    auto device = open(f);
    if (!device || !*device) return device;
    return std::make_unique<MeasuredOutput>(std::move(*device), pacing);
  };
}
} // namespace long_probe
