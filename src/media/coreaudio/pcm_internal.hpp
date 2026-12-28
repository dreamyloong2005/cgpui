#pragma once

#include "cgpui/media/output.hpp"

#include <array>
#include <atomic>

namespace cgpui::media::coreaudio {

// One worker, one HAL render thread. Only the worker allocates, moves
// or releases vectors. A slot belongs to the callback from publication
// through the release-store of a played cursor at or beyond slot.end.
class Pcm {
 public:
  // Configure and reset only while the audio unit is stopped.
  [[nodiscard]] Result<void> configure(Format source, std::uint32_t sink_rate);
  void reset();
  [[nodiscard]] Result<void> submit(std::vector<std::int16_t> samples);
  [[nodiscard]] Result<void> rate(float multiplier);
  [[nodiscard]] Result<void> gain(float volume);
  [[nodiscard]] OutputStatus status();

  // Planar Float32. A null right plane requests mono downmix.
  void render(float* left, float* right, std::size_t frames) noexcept;

 private:
  struct Slot {
    std::vector<std::int16_t> samples;
    std::uint64_t begin = 0, end = 0;
  };
  std::array<Slot, output_slots> slots_{};
  std::uint32_t channels_ = 0, source_rate_ = 0;
  std::uint64_t denominator_ = 0;
  std::uint64_t retired_ = 0, written_ = 0, submitted_ = 0; // worker
  std::uint64_t reading_ = 0, cursor_ = 0, phase_ = 0;     // callback
  std::atomic<std::uint64_t> published_{0}, played_{0};
  std::atomic<float> volume_{1}, multiplier_{1};
};

} // namespace cgpui::media::coreaudio
