#include "stream_internal.hpp"

#include <utility>

namespace cgpui::media::detail {

bool Stream::audio_finished() const {
  return !audio || (!block && lookahead.empty() && (eof || decoder->audio_finished()));
}

Result<void> Stream::fill(std::stop_token stop) {
  for (unsigned i = 0; i < 64; ++i) {
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    const bool full = audio && (buffers.queued >= output_slots ||
        buffers.submitted - buffers.played >= view.format.sample_rate / 5);
    if (!full && block) {
      if (auto ok = send(); !ok) return ok;
      continue;
    }
    if (!full && !lookahead.empty()) {
      auto pcm = std::move(lookahead.front());
      lookahead.pop_front();
      ahead_bytes -= pcm.pcm.capacity() * sizeof(std::int16_t);
      if (auto ok = stage(std::move(pcm)); !ok) return ok;
      continue;
    }
    if (eof) break;
    // A stream may begin with a large PCM packet or several smaller ones.
    // A paused preview must not depend on a running device consuming them.
    if (full && (!view.format.width || view.frame || !pending.empty() || decoder->video_finished() ||
                 lookahead.size() >= 32 || ahead_bytes >= output_block_bytes)) break;
    const auto frame_size = view.format.width * view.format.height * 4;
    if (pending.size() >= video_slots || frame_size > video_bytes - bytes) {
      if (full || audio_finished()) break;
      const auto padded = fill_audio_gap();
      if (!padded) return std::unexpected(padded.error());
      if (*padded) continue;
      if (buffers.queued) break;
    }
    auto sample = decoder->next(stop);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (!sample) return std::unexpected(sample.error());
    if (auto* pcm = std::get_if<AudioBlock>(&*sample)) {
      if (full) {
        const auto size = pcm->pcm.capacity() * sizeof(std::int16_t);
        if (size > output_block_bytes - ahead_bytes || lookahead.size() >= 32)
          return std::unexpected(Error::limit);
        ahead_bytes += size;
        lookahead.push_back(std::move(*pcm));
      } else if (auto ok = stage(std::move(*pcm)); !ok) return ok;
    } else if (auto* video = std::get_if<VideoFrame>(&*sample)) {
      if (auto ok = enqueue(std::move(*video)); !ok) return ok;
    } else eof = true;
  }
  return {};
}

} // namespace cgpui::media::detail
