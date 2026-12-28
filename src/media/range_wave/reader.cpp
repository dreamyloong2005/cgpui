#include "reader_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::media::range_wave {

Reader::Reader(RangeGrant grant, Format format, std::uint64_t frames)
    : grant_(std::move(grant)), format_(format), frames_(frames) {}

Format Reader::format() const { return format_; }
bool Reader::audio_finished() const { return cursor_ == frames_; }
bool Reader::video_finished() const { return true; }

bool Reader::cancelled(std::stop_token stop) const {
  return stop.stop_requested() || grant_.revoked.stop_requested();
}

std::optional<Time> Reader::next_audio_pts() const {
  if (audio_finished()) return {};
  return Time(cursor_ * 1'000'000 / format_.sample_rate);
}

Result<void> Reader::seek(Time target, std::stop_token stop) {
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  if (target < Time{} || target > format_.duration) return std::unexpected(Error::seek);
  cursor_ = (target.count() * format_.sample_rate + 999'999) / 1'000'000;
  return {};
}

Result<void> Reader::refill(std::stop_token stop) {
  const auto width = 2 * format_.channels;
  const auto count = std::min<std::uint64_t>(frames_ - cursor_, byte_range::window_bytes / width);
  // Never expose partial, cancelled or mismatched bytes as a cache hit.
  begin_ = end_ = 0;
  cache_.resize(static_cast<std::size_t>(count * width));
  const auto first = header_bytes + cursor_ * width;
  if (auto ok = byte_range::fetch(grant_, first, cache_, stop); !ok) return ok;
  begin_ = cursor_;
  end_ = cursor_ + count;
  return {};
}

Result<Sample> Reader::next(std::stop_token stop) try {
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  const auto pts = next_audio_pts();
  if (!pts) return Sample{End{}};
  if (cursor_ < begin_ || cursor_ >= end_) {
    if (auto ok = refill(stop); !ok) return std::unexpected(ok.error());
  }
  const auto frames = std::min<std::uint64_t>(end_ - cursor_, format_.sample_rate / 25);
  const auto samples = static_cast<std::size_t>(frames * format_.channels);
  AudioBlock block{*pts, std::vector<std::int16_t>(samples)};
  const auto* p = cache_.data() + (cursor_ - begin_) * format_.channels * 2;
  for (auto& sample : block.pcm) {
    sample = static_cast<std::int16_t>(p[0] | (p[1] << 8));
    p += 2;
  }
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  cursor_ += frames;
  return Sample{std::move(block)};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::range_wave
