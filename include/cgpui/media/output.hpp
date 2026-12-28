#pragma once

#include "cgpui/media/decoder.hpp"

#include <string>
#include <string_view>

namespace cgpui::media {

// A point-in-time backend snapshot. Use the opaque UTF-8 ID, not the
// display label or list position, to open a particular render endpoint.
struct OutputDevice {
  std::string id, label;
};
inline constexpr std::size_t output_device_id_limit = 1024, output_device_limit = 256;

// Subscribe before enumerating. A notification invalidates the snapshot;
// it is not a command to reroute playback. Events may coalesce. Create,
// wait and destroy on one worker, independently of the playback worker.
class OutputWatch {
 public:
  virtual ~OutputWatch() = default;
  // 0..60,000 ms. False means timeout, not an empty list. Requesting stop
  // from another thread interrupts a wait with Error::cancelled.
  [[nodiscard]] virtual Result<bool> wait(std::chrono::milliseconds timeout, std::stop_token stop = {}) = 0;
};

// Clock counts PCM frames consumed by the output since reset(), not a
// wall time or a measurement of the instant sound reaches a listener.
struct OutputStatus {
  std::uint64_t played = 0;
  std::uint64_t submitted = 0;
  std::size_t queued = 0;
  // Backend underflow notifications while client PCM was still waiting
  // to be written, since reset(). Empty when not observed by this driver.
  std::optional<std::uint64_t> output_starvations;
};

// Drive on the decoder worker. Implementations own submitted PCM through
// consumption; reset discards all buffers, resets the clock and pauses.
// submit() must accept an aligned nonempty block up to 1 MiB when queued
// is below output_slots. No caller interaction on the audio callback.
inline constexpr std::size_t output_slots = 8;
inline constexpr std::size_t output_block_bytes = 1024 * 1024;
inline constexpr float min_playback_rate = 0.5F, max_playback_rate = 2.0F;

class AudioOutput {
 public:
  virtual ~AudioOutput() = default;
  [[nodiscard]] virtual Result<void> reset() = 0;
  [[nodiscard]] virtual Result<void> submit(std::vector<std::int16_t> pcm) = 0;
  [[nodiscard]] virtual Result<void> running(bool enabled) = 0;
  [[nodiscard]] virtual Result<void> gain(float volume) = 0;
  [[nodiscard]] virtual bool supports_rate() const;
  // Changes consumption speed, not the units of OutputStatus. May change
  // pitch. The default only accepts normal speed; reapply after reset().
  [[nodiscard]] virtual Result<void> rate(float multiplier);
  [[nodiscard]] virtual Result<OutputStatus> status() = 0;
};

} // namespace cgpui::media
