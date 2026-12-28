#include "sndfile_internal.hpp"

#ifdef CGPUI_HAS_SNDFILE_HEADER
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace cgpui::media::sndfile {

Format Reader::format() const { return format_; }
bool Reader::audio_finished() const { return cursor_ == frames_; }

Result<void> Reader::position(sf_count_t frame, std::stop_token stop) {
  // Seeking exactly to EOF is not supported by all codecs. Mark it
  // logically; a following seek back will explicitly position the file.
  if (frame != frames_) {
    aligned_ = false;
    const auto at = seek_(file_, frame, SEEK_SET);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (at != frame) return std::unexpected(Error::seek);
  }
  cursor_ = frame;
  aligned_ = true;
  return {};
}

Result<void> Reader::seek(Time target, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (target < Time{} || target > format_.duration) return std::unexpected(Error::seek);
  // First whole frame at or after the target. Seven days at 192 kHz
  // bounds both this product and the inverse conversion in next().
  return position((target.count() * format_.sample_rate + 999'999) / 1'000'000, stop);
}

Result<void> Reader::read(AudioBlock& block, sf_count_t count) {
  if (floating_) scratch_.resize(block.pcm.size());
  // A cancelled call or a short read can advance the codec. Do not commit
  // that offset; next() will realign to the last published cursor on retry.
  aligned_ = false;
  const auto got = floating_ ? read_float_(file_, scratch_.data(), count)
                             : read_short_(file_, block.pcm.data(), count);
  if (got < 0 || error_(file_) != SF_ERR_NO_ERROR) return std::unexpected(Error::decode);
  if (got != count) return std::unexpected(Error::corrupt);
  if (floating_) {
    // Raw floating files aren't implicitly normalized by sf_readf_short.
    // Clip locally rather than asking the codec to scan the whole stream.
    for (std::size_t i = 0; i < scratch_.size(); ++i) {
      const auto sample = scratch_[i];
      if (!std::isfinite(sample)) return std::unexpected(Error::corrupt);
      const auto value = std::lround(std::clamp(sample, -1.0F, 1.0F) * 32768);
      block.pcm[i] = static_cast<std::int16_t>(std::min(value, 32767L));
    }
  }
  return {};
}

Result<Sample> Reader::next(std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (audio_finished()) return Sample{End{}};
  if (!aligned_) {
    if (auto ok = position(cursor_, stop); !ok) return std::unexpected(ok.error());
  }
  const auto count = std::min<sf_count_t>(frames_ - cursor_, format_.sample_rate / 25);
  AudioBlock block;
  block.pts = Time(cursor_ * 1'000'000 / format_.sample_rate);
  block.pcm.resize(static_cast<std::size_t>(count) * format_.channels);
  const auto status = read(block, count);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!status) return std::unexpected(status.error());
  cursor_ += count;
  aligned_ = true;
  return Sample{std::move(block)};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::sndfile
#endif
