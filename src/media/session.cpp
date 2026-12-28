#include "session_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::media {

MediaSession::State::State(OpenDecoder decoder, OpenOutput output)
    : decode(std::move(decoder)),
      request{.output = output ? std::make_shared<const OpenOutput>(std::move(output)) : nullptr},
      worker([this] { run(); }) {}

MediaSession::State::~State() {
  std::unique_lock lock(mutex);
  quit = true;
  auto prior = request.cancel;
  lock.unlock();
  prior.request_stop();
  changed.notify_one();
  worker.join();
}

void MediaSession::State::notify() {
  ++request.version;
  if (visible.wants_play != request.play) visible.play_pending = playable();
  if (visible.volume != request.volume || visible.muted != request.muted)
    visible.gain_pending = playable() && visible.format.channels && visible.phase != Phase::ended;
  visible.volume = request.volume;
  visible.rate = request.rate;
  visible.muted = request.muted;
  visible.wants_play = request.play;
  changed.notify_one();
}

bool MediaSession::State::playable() const {
  return request.active && !request.suspended && visible.phase != Phase::failed;
}

void MediaSession::State::replace(std::unique_lock<std::mutex>& lock, Time target) {
  request.target = target;
  visible.generation = ++request.generation;
  // The requested start can exceed the duration until the worker has
  // validated the format. Never publish an out-of-range playhead.
  visible.position = visible.format.duration > Time{} ? target : Time{};
  visible.metrics.played = visible.metrics.submitted = 0;
  visible.metrics.output_starvations.reset();
  visible.frame.reset();
  auto prior = std::exchange(request.cancel, std::stop_source{});
  notify();
  // Providers can have synchronous stop callbacks. Never run them under
  // the snapshot lock, even if an open or seek is currently blocked.
  lock.unlock();
  prior.request_stop();
}

MediaSession::MediaSession(OpenDecoder decoder, OpenOutput audio)
    : state_(std::make_unique<State>(std::move(decoder), std::move(audio))) {}
MediaSession::~MediaSession() = default;

void MediaSession::close() {
  auto& s = *state_;
  std::unique_lock lock(s.mutex);
  if (!s.request.active) return;
  s.request.active = s.request.play = false;
  s.request.suspended = s.request.retain_decoder = false;
  s.request.path.clear();
  s.visible = {};
  s.replace(lock, {});
}

bool MediaSession::play() {
  auto& s = *state_;
  std::unique_lock lock(s.mutex);
  if (!s.playable() || s.request.play) return false;
  s.request.play = true;
  if (s.visible.phase == Phase::ended) {
    s.visible.phase = Phase::buffering;
    s.replace(lock, {});
  } else s.notify();
  return true;
}

bool MediaSession::pause() {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  if (!s.playable() || !s.request.play) return false;
  s.request.play = false;
  s.notify();
  return true;
}

bool MediaSession::seek(Time target) {
  auto& s = *state_;
  std::unique_lock lock(s.mutex);
  if (!s.playable() || s.visible.phase == Phase::opening ||
      target < Time{} || target > s.visible.format.duration) return false;
  s.visible.phase = Phase::buffering;
  s.replace(lock, target);
  return true;
}

void MediaSession::set_volume(float volume) {
  if (!std::isfinite(volume)) return;
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  volume = std::clamp(volume, 0.0F, 1.0F);
  if (volume == s.request.volume) return;
  s.request.volume = volume;
  s.notify();
}

void MediaSession::set_muted(bool muted) {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  if (s.request.muted == muted) return;
  s.request.muted = muted;
  s.notify();
}

bool MediaSession::set_rate(float multiplier) {
  if (!std::isfinite(multiplier) || multiplier < min_playback_rate ||
      multiplier > max_playback_rate) return false;
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  if (s.request.rate == multiplier) return false;
  s.request.rate = multiplier;
  s.visible.rate_pending = s.playable() && s.visible.phase != Phase::ended;
  s.notify();
  return true;
}

Playback MediaSession::status() const {
  std::lock_guard lock(state_->mutex);
  return state_->visible;
}

} // namespace cgpui::media
