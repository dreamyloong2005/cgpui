#include "pulse_output_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::media::pulse {

Result<void> Output::submit(std::vector<std::int16_t> pcm) {
  if (!stream_) return std::unexpected(Error::unavailable);
  if (pcm.empty() || pcm.size() % format_.channels) return std::unexpected(Error::unsupported);
  const auto frames = pcm.size() / format_.channels;
  if (pcm.capacity() > output_block_bytes / sizeof(std::int16_t) || clock_.queued == output_slots ||
      frames > std::numeric_limits<std::uint64_t>::max() - clock_.submitted)
    return std::unexpected(Error::limit);
  auto& packet = queue_[(first_ + clock_.queued) % output_slots];
  packet = {std::move(pcm), clock_.submitted, clock_.submitted + frames};
  clock_.submitted = packet.end;
  ++clock_.queued;
  return {};
}

// Keep the original PCM until the server read cursor has passed it. The
// server's writable size is a byte count, not a playback clock.
bool Output::push() {
  const auto bytes = api_.stream_writable_size(stream_);
  if (bytes == std::size_t(-1)) return false;
  const auto channels = format_.channels;
  auto available = bytes / (channels * sizeof(std::int16_t));
  for (std::size_t i = 0; available && i < clock_.queued; ++i) {
    const auto& packet = queue_[(first_ + i) % output_slots];
    while (available && written_ < packet.end) {
      const auto frames = std::min<std::size_t>({available, samples_.size() / channels,
                                                 std::size_t(packet.end - written_)});
      const auto* input = packet.pcm.data() + (written_ - packet.begin) * channels;
      const auto count = frames * channels;
      if (!gain_) std::fill_n(samples_.data(), count, 0);
      else std::transform(input, input + count, samples_.data(), [this](auto sample) {
        return static_cast<std::int16_t>(std::lround(sample * gain_));
      });
      if (api_.stream_write(stream_, samples_.data(), count * sizeof(std::int16_t), nullptr, 0,
                            PA_SEEK_RELATIVE) < 0) return false;
      written_ += frames;
      available -= frames;
    }
  }
  return true;
}

void Output::consume() {
  const auto* info = api_.stream_get_timing_info(stream_);
  if (!info || info->read_index_corrupt || info->read_index < 0) return;
  const auto frames = std::uint64_t(info->read_index) / (format_.channels * sizeof(std::int16_t));
  clock_.played = std::max(clock_.played, origin_ + std::min(frames, written_ - origin_));
  while (clock_.queued && queue_[first_].end <= clock_.played) {
    queue_[first_] = {};
    first_ = (first_ + 1) % output_slots;
    --clock_.queued;
  }
}

// One asynchronous timing request at a time, driven by the worker's poll.
bool Output::refresh() {
  if (timing_) {
    const auto state = api_.operation_get_state(timing_);
    if (state == PA_OPERATION_RUNNING) return true;
    api_.operation_unref(std::exchange(timing_, nullptr));
    if (state != PA_OPERATION_DONE) return false;
    consume();
  }
  timing_ = api_.stream_update_timing_info(stream_, nullptr, nullptr);
  return timing_ != nullptr;
}

Result<OutputStatus> Output::status() {
  const auto previous = clock_.played;
  if (!stream_ || !dispatch() || (running_ && (!refresh() || !push())))
    return std::unexpected(Error::unavailable);
  // A suspended server can keep the socket open without answering timing
  // queries. Fail an active backlog rather than advancing on a fake clock
  // or leaving the player in "playing" indefinitely. Idle is not a stall.
  if (!running_ || !clock_.queued || clock_.played != previous) stalled_since_ = {};
  else {
    const auto now = std::chrono::steady_clock::now();
    if (stalled_since_ == decltype(now){}) stalled_since_ = now;
    if (now - stalled_since_ >= std::chrono::seconds(3)) return std::unexpected(Error::unavailable);
  }
  return clock_;
}

Result<void> Output::running(bool enabled) {
  if (!stream_ || !dispatch()) return std::unexpected(Error::unavailable);
  if (running_ == enabled) return {};
  if (enabled && !push()) return std::unexpected(Error::unavailable);
  if (!wait(api_.stream_cork(stream_, !enabled, completed, this)))
    return std::unexpected(Error::unavailable);
  running_ = enabled;
  stalled_since_ = {};
  if (!enabled) {
    // Settle the final read position once. Later paused status() calls
    // must not move the clock even when older replies arrive late.
    if (!wait(api_.stream_update_timing_info(stream_, completed, this)))
      return std::unexpected(Error::unavailable);
    consume();
  }
  return {};
}

Result<void> Output::gain(float volume) {
  if (!std::isfinite(volume) || volume < 0 || volume > 1) return std::unexpected(Error::unsupported);
  if (!stream_) return std::unexpected(Error::unavailable);
  if (volume == gain_) return {};
  gain_ = volume;
  if (written_ == clock_.played) return {};
  return requeue();
}

// Never change system volume. Requeue only the unconsumed portion with
// the new settings, including PCM written before a paused mute request.
Result<void> Output::requeue() {
  const auto resume = running_;
  if (auto stopped = running(false); !stopped) return stopped;
  if (!connect()) return std::unexpected(Error::unavailable);
  return running(resume);
}

} // namespace cgpui::media::pulse
#endif
