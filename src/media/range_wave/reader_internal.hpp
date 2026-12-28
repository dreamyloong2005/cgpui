#pragma once

#include "cgpui/media/range_wave.hpp"
#include "../byte_range_internal.hpp"

namespace cgpui::media::range_wave {

inline constexpr std::size_t header_bytes = 44;

class Reader final : public Decoder {
 public:
  Reader(RangeGrant grant, Format format, std::uint64_t frames);
  Format format() const override;
  bool audio_finished() const override;
  bool video_finished() const override;
  std::optional<Time> next_audio_pts() const override;
  Result<void> seek(Time target, std::stop_token stop) override;
  Result<Sample> next(std::stop_token stop) override;

 private:
  bool cancelled(std::stop_token stop) const;
  Result<void> refill(std::stop_token stop);

  RangeGrant grant_;
  Format format_;
  std::uint64_t frames_, cursor_ = 0;
  std::vector<std::uint8_t> cache_;
  std::uint64_t begin_ = 0, end_ = 0; // Frame range of a fully validated response.
};

} // namespace cgpui::media::range_wave
