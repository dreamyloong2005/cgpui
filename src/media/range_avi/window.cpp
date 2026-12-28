#include "source_internal.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace cgpui::media::range_avi {

Source::Source(RangeGrant grant) : grant_(std::move(grant)) {
  bytes = grant_.bytes;
  revoked = grant_.revoked;
}

Result<void> Source::fill(std::uint64_t at, std::uint64_t limit, std::stop_token stop) {
  begin_ = end_ = 0;
  const auto count = std::min<std::uint64_t>(limit - at, byte_range::window_bytes);
  cache_.resize(static_cast<std::size_t>(count));
  if (auto ok = byte_range::fetch(grant_, at, cache_, stop); !ok) return ok;
  begin_ = at;
  end_ = at + count;
  return {};
}

Result<void> Source::read(std::uint64_t at, std::span<std::uint8_t> data, std::stop_token stop) {
  if (stop.stop_requested() || revoked.stop_requested()) return std::unexpected(Error::cancelled);
  // Never prefetch a media packet while parsing hdrl or idx1. Large DIB
  // strips may straddle windows, but a failed refill publishes no bytes.
  const auto limit = at < first_ ? first_ : at < table_ ? table_ : bytes;
  if (at > limit || data.size() > limit - at) return std::unexpected(Error::corrupt);
  if (at < first_) {
    std::memcpy(data.data(), prefix_.data() + at, data.size());
    return {};
  }
  while (!data.empty()) {
    if (at < begin_ || at >= end_) {
      if (auto ok = fill(at, limit, stop); !ok) return ok;
    }
    const auto n = std::min(data.size(), static_cast<std::size_t>(end_ - at));
    std::memcpy(data.data(), cache_.data() + (at - begin_), n);
    at += n;
    data = data.subspan(n);
    if (stop.stop_requested() || revoked.stop_requested()) return std::unexpected(Error::cancelled);
  }
  return {};
}

} // namespace cgpui::media::range_avi
