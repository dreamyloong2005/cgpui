#include "cgpui/media/waveform.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace cgpui::media {

Waveform::Waveform(unsigned channels, std::uint64_t frames, std::size_t columns)
    : channels_(channels), frames_(frames), columns_(columns) {
  if (!channels || channels > 2 || !frames || !columns || columns > 65536 ||
      frames > std::numeric_limits<std::uint64_t>::max() / columns)
    throw std::invalid_argument("Invalid waveform dimensions");
  if (frames < columns) columns_ = static_cast<std::size_t>(frames);
  bins_.resize(channels_ * columns_);
}

bool Waveform::append(std::span<const std::int16_t> input) {
  if (input.size() % channels_ || input.size() / channels_ > frames_ - consumed_) return false;
  for (std::size_t i = 0; i < input.size(); i += channels_, ++consumed_) {
    const auto at = static_cast<std::size_t>(consumed_ * columns_ / frames_);
    for (unsigned c = 0; c < channels_; ++c) {
      auto& peak = bins_[c * columns_ + at];
      const auto sample = input[i + c];
      if (at == used_) peak = {sample, sample};
      else {
        peak.low = std::min(peak.low, sample);
        peak.high = std::max(peak.high, sample);
      }
    }
    used_ = at + 1;
  }
  return true;
}

std::uint64_t Waveform::consumed() const { return consumed_; }
bool Waveform::complete() const { return consumed_ == frames_; }

std::span<const Peak> Waveform::peaks(unsigned channel) const {
  if (channel >= channels_) return {};
  return {bins_.data() + channel * columns_, used_};
}

} // namespace cgpui::media
