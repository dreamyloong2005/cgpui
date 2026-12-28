#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cgpui::media {

struct Peak {
  std::int16_t low, high;
  bool operator==(const Peak&) const = default;
};

// Incremental overview for a known-length, gapless PCM16 stream. Storage
// depends only on channels (1 or 2) and display columns (1..65536).
class Waveform {
 public:
  Waveform(unsigned channels, std::uint64_t frames, std::size_t columns);
  // Interleaved whole frames only. Misaligned or excess input leaves the
  // overview unchanged. Sample counts are per channel, never bytes.
  bool append(std::span<const std::int16_t> interleaved);
  [[nodiscard]] std::uint64_t consumed() const;
  [[nodiscard]] bool complete() const;
  // Only columns reached so far, including the last partial column.
  [[nodiscard]] std::span<const Peak> peaks(unsigned channel) const;

 private:
  unsigned channels_;
  std::uint64_t frames_, consumed_ = 0;
  std::size_t columns_, used_ = 0;
  std::vector<Peak> bins_;
};

} // namespace cgpui::media
