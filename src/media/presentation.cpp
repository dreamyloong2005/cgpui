#include "session_internal.hpp"

namespace cgpui::media {

bool Playback::needs_poll() const {
  if (phase == Phase::suspended) return false;
  if (phase == Phase::suspending) return true;
  return wants_play || play_pending || rate_pending || gain_pending || phase == Phase::opening ||
         phase == Phase::buffering || phase == Phase::playing;
}

bool MediaSession::presentation_changed(const Playback& shown, Time interval) const {
  std::lock_guard lock(state_->mutex);
  const auto& next = state_->visible;
  if (next.generation != shown.generation || next.phase != shown.phase || next.frame != shown.frame ||
      next.wants_play != shown.wants_play || next.play_pending != shown.play_pending ||
      next.muted != shown.muted || next.volume != shown.volume ||
      next.rate != shown.rate || next.rate_supported != shown.rate_supported ||
      next.rate_pending != shown.rate_pending || next.gain_pending != shown.gain_pending) return true;
  // Audio-only views draw the waveform as additional PCM becomes available.
  if (!next.format.width && next.metrics.submitted != shown.metrics.submitted) return true;
  if (next.position == shown.position) return false;
  return shown.position < Time{} || next.position < shown.position || next.position - shown.position >= interval;
}

} // namespace cgpui::media
