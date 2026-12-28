#include "stream_internal.hpp"

namespace cgpui::media {

bool MediaSession::suspend() {
  auto& s = *state_;
  std::unique_lock lock(s.mutex);
  auto& p = s.visible;
  if (!s.playable() || p.phase == Phase::ended) return false;
  s.request.suspended = true;
  s.request.retain_decoder = p.format.duration > Time{};
  // Even if resume wins before the worker observes this generation, a
  // late output from the old generation must be retired before playback.
  ++s.request.output_epoch;
  p.phase = Phase::suspending;
  p.play_pending = p.rate_pending = p.gain_pending = false;
  // During a fresh open the target is private until the format is known.
  s.replace(lock, s.request.retain_decoder ? p.position : s.request.target);
  return true;
}

bool MediaSession::resume() {
  auto& s = *state_;
  std::unique_lock lock(s.mutex);
  if (!s.request.suspended) return false;
  s.request.suspended = false;
  s.visible.phase = s.request.retain_decoder ? Phase::buffering : Phase::opening;
  s.replace(lock, s.request.target);
  return true;
}

void MediaSession::State::park(const detail::Request& job, std::unique_ptr<detail::Stream>& stream) {
  // Release backend-owned buffers without holding the public snapshot
  // lock. Never keep a previous source or an unaccepted partial open.
  if (stream && job.retain_decoder && stream->view.source == job.source) {
    stream->audio.reset();
    stream->discard_buffers();
  } else {
    stream.reset();
  }
  std::lock_guard lock(mutex);
  if (request.generation == job.generation) {
    visible.metrics.stale = stale;
    visible.phase = Phase::suspended;
  }
}

} // namespace cgpui::media
