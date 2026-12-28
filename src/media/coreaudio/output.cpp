#include "output_internal.hpp"

#include <utility>

namespace cgpui::media::coreaudio {

Result<void> Output::running(bool enabled) {
  if (failed_) return std::unexpected(Error::unavailable);
  if (running_ == enabled) return {};
  if (enabled) {
    if (!connected() || AudioOutputUnitStart(unit_) != noErr) failed_ = true;
  } else {
    // Stop the render thread before reporting a stable paused cursor.
    // Do not reuse the ring if HAL failed to quiesce.
    if (AudioOutputUnitStop(unit_) != noErr || rendering_.test(std::memory_order_acquire)) failed_ = true;
  }
  if (failed_) return std::unexpected(Error::unavailable);
  running_ = enabled;
  progress_ = {};
  if (enabled) progress_.observe(pcm_.status(), Clock::now());
  return {};
}

Result<void> Output::reset() {
  if (auto stopped = running(false); !stopped) return stopped;
  if (!connected() || AudioUnitReset(unit_, kAudioUnitScope_Global, 0) != noErr) {
    failed_ = true;
    return std::unexpected(Error::unavailable);
  }
  pcm_.reset();
  progress_ = {};
  return {};
}

Result<void> Output::submit(std::vector<std::int16_t> pcm) {
  if (failed_) return std::unexpected(Error::unavailable);
  auto submitted = pcm_.submit(std::move(pcm));
  if (submitted && running_) progress_.observe(pcm_.status(), Clock::now());
  return submitted;
}

Result<void> Output::gain(float volume) {
  if (failed_) return std::unexpected(Error::unavailable);
  return pcm_.gain(volume);
}

bool Output::supports_rate() const { return true; }

Result<void> Output::rate(float multiplier) {
  if (failed_) return std::unexpected(Error::unavailable);
  return pcm_.rate(multiplier);
}

Result<OutputStatus> Output::status() {
  using namespace std::chrono_literals;
  const auto now = Clock::now();
  if (now >= check_at_) {
    if (!connected()) failed_ = true;
    check_at_ = now + 250ms;
  }
  const auto progress = pcm_.status();
  // Device disappearance and a stopped callback are both recoverable
  // through reopen_output. Never substitute a wall clock for consumption.
  if (running_) {
    progress_.observe(progress, now);
    if (progress_.stalled(now)) failed_ = true;
  }
  if (failed_) return std::unexpected(Error::unavailable);
  return progress;
}

} // namespace cgpui::media::coreaudio
