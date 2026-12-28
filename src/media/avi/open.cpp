#include "reader_internal.hpp"

#include <utility>

namespace cgpui::media::avi {

Result<void> Reader::open(std::unique_ptr<IndexedSource> source, std::stop_token stop, DecodeJpeg jpeg) {
  return initialize(file_.open(std::move(source), stop), stop, jpeg);
}

Result<void> Reader::initialize(Result<Range> root, std::stop_token stop, DecodeJpeg jpeg) {
  if (!root) return std::unexpected(root.error());
  Range header, movie;
  while (root->begin != root->end) {
    auto chunk = file_.next(*root, stop);
    if (!chunk) return std::unexpected(chunk.error());
    if (chunk->type == tag("hdrl")) {
      if (header.begin) return std::unexpected(Error::corrupt);
      header = chunk->data;
    } else if (chunk->type == tag("movi")) {
      if (movie.begin) return std::unexpected(Error::unsupported);
      movie = chunk->data;
    } else if (chunk->id == tag("idx1") && chunk->size % 16) {
      return std::unexpected(Error::corrupt);
    }
  }
  if (!header.begin || !movie.begin) return std::unexpected(Error::corrupt);
  const auto layout = describe(file_, header, stop);
  if (!layout) return std::unexpected(layout.error());
  info_ = *layout;
  if (file_.indexed() && (info_.video.stream != 0 || (info_.audio.stream != -1 && info_.audio.stream != 1)))
    return std::unexpected(Error::unsupported);
  // The local MJPEG adapter can also open DIB. Indexed grants select a
  // single codec: reject a mismatch before walking the packet descriptors.
  if (info_.mjpeg ? !jpeg : (file_.indexed() && jpeg)) return std::unexpected(Error::unsupported);
  decode_jpeg_ = jpeg;
  // Local files rebuild from movi without trusting idx1. Indexed sources
  // supply descriptors here; decode verifies every referenced chunk.
  auto index = index_movie(file_, info_, movie, stop);
  if (!index) return std::unexpected(index.error());
  index_ = std::move(*index);
  return seek({}, stop);
}

Format Reader::format() const { return info_.format; }
bool Reader::audio_finished() const { return packet_ == index_.packets.size(); }
bool Reader::video_finished() const { return frame_ == index_.frames.size(); }
std::optional<Time> Reader::next_audio_pts() const {
  if (audio_finished()) return {};
  return audio_time(info_.format, sample_);
}

Result<std::unique_ptr<Decoder>> open_indexed(
    std::unique_ptr<IndexedSource> source, std::stop_token stop, DecodeJpeg jpeg) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!source) return std::unexpected(Error::unavailable);
  const auto revoked = source->revoked;
  if (revoked.stop_requested()) return std::unexpected(Error::cancelled);
  auto reader = std::make_unique<Reader>();
  const auto ready = reader->open(std::move(source), stop, jpeg);
  if (stop.stop_requested() || revoked.stop_requested()) return std::unexpected(Error::cancelled);
  if (!ready) return std::unexpected(ready.error());
  return reader;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::avi
