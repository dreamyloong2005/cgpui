#include "player_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::media {

Player::State::State(ImageAssetId id, MediaSession& owner, AudioControls controls)
    : session(owner), audio_controls(controls) { image.id = id; }
Player::Player(ImageAssetId id, MediaSession& owner) : Player(id, owner, AudioControls::enabled) {}
Player::Player(ImageAssetId id, MediaSession& owner, AudioControls controls)
    : state_(std::make_shared<State>(id, owner, controls)) {}
Player::~Player() = default;

Player::State::Control Player::State::primary() const {
  return snapshot.phase == Phase::failed && snapshot.output_lost ? Control::output : Control::play;
}

const char* Player::State::primary_label(bool accessible) const {
  if (primary() == Control::output) return accessible ? "Retry audio output" : "Retry";
  return snapshot.wants_play ? "Pause" : "Play";
}

const char* Player::State::mute_label() const {
  if (audio_controls == AudioControls::disabled) return snapshot.muted ? "Muted" : "Sound on";
  return snapshot.muted ? "Unmute" : "Mute";
}

const Playback& Player::playback() const { return state_->snapshot; }
Rect Player::video_bounds() const { return state_->ready ? state_->video : Rect{}; }
Rect Player::seek_bounds() const { return state_->controls_visible() ? state_->seek : Rect{}; }
Rect Player::volume_bounds() const { return state_->controls_visible() ? state_->volume : Rect{}; }
std::size_t Player::uploads() const { return state_->uploads; }
std::optional<Time> Player::preview() const { return state_->drag ? state_->drag->target : std::nullopt; }
void Player::request_upload() { state_->pending = true; }
bool Player::layout(Rect bounds) { return state_->layout(bounds, nullptr); }
bool Player::layout(Rect bounds, const WindowRuntimeContext& cx) { return state_->layout(bounds, &cx); }

void Player::set_immersive(bool enabled) {
  if (state_->immersive != enabled) {
    state_->immersive = enabled;
    state_->revealed = state_->drag.has_value();
  }
}

bool Player::State::controls_visible() const {
  return ready && (!immersive || !snapshot.format.width || revealed || snapshot.phase == Phase::failed);
}

bool Player::State::layout(Rect region, const WindowRuntimeContext* cx) {
  auto next = session.status();
  const bool changed = next.generation != snapshot.generation;
  // Cancel against the old snapshot, never restore a drag's saved volume
  // into a replacement file or a newer seek generation.
  if (changed && drag) end_drag(true, cx);
  if (changed || next.frame != snapshot.frame) pending = true;
  snapshot = std::move(next);
  if (track && track_source != snapshot.source) {
    track.reset();
    show_captions = false;
  }
  const auto [x, y] = region.origin;
  const auto [w, h] = region.size;
  ready = image.id.value && std::isfinite(x + w) && std::isfinite(y + h) &&
          w >= 430 && h >= 240 && x + w > x && y + h > y;
  if (drag && !enabled(drag->control)) end_drag(true, cx);
  if (!ready) return false;
  bounds = region;
  const auto bottom = y + h;
  const bool compact = w < 620;
  const auto row = bottom - (compact ? 84 : 46);
  const auto controls_top = row - 62;
  const bool fullscreen_video = immersive && snapshot.format.width && snapshot.phase != Phase::failed;
  stage = fullscreen_video ? region : Rect{{x, y}, {w, controls_top - y}};
  speed = {{x + w - (compact ? 80 : 288), row}, {64, 32}};
  captions = {{speed.origin.x - 52, row}, {44, 32}};
  subtitle_area = {{x + 12, (controls_visible() ? controls_top : bottom) - 74}, {w - 24, 64}};
  seek = {{x + 18, row - 54}, {w - 36, 40}};
  play = {{x + 16, row}, {76, 32}};
  mute = {{compact ? x + 16 : x + w - 216, bottom - 46}, {74, 32}};
  volume = {{mute.origin.x + 84, bottom - 46}, {x + w - 136 - mute.origin.x, 32}};
  video = {};
  const auto& f = snapshot.format;
  if (f.width && f.height) {
    const auto factor = std::min(stage.size.width / f.width, stage.size.height / f.height);
    const Size fitted{factor * f.width, factor * f.height};
    video = {{x + (w - fitted.width) / 2, y + (stage.size.height - fitted.height) / 2}, fitted};
  }
  return true;
}

std::string Player::State::speed_label() const {
  const auto hundredths = std::lround(snapshot.rate * 100);
  auto label = std::to_string(hundredths / 100);
  if (hundredths % 100) {
    label += '.';
    label += static_cast<char>('0' + hundredths / 10 % 10);
    if (hundredths % 10) label += static_cast<char>('0' + hundredths % 10);
  }
  return label + "x";
}

std::string Player::state_label() const {
  const auto& p = playback();
  switch (p.phase) {
    case Phase::closed: return "Closed";
    case Phase::opening: return "Opening";
    case Phase::buffering: return "Buffering";
    case Phase::playing: return "Playing";
    case Phase::paused: return "Paused";
    case Phase::suspending: return "Suspending";
    case Phase::suspended: return "Suspended";
    case Phase::ended: return "Ended";
    case Phase::failed:
      if (p.output_lost) return "Audio output lost";
      break;
  }
  switch (p.error.value_or(Error::decode)) {
    case Error::unavailable: return "Backend unavailable";
    case Error::io: return "Cannot read file";
    case Error::unsupported: return "Unsupported format";
    case Error::corrupt: return "Damaged media";
    case Error::limit: return "Media limit exceeded";
    case Error::cancelled: return "Cancelled";
    case Error::seek: return "Seek failed";
    default: return "Decode failed";
  }
}

Time Player::State::position() const {
  return drag && drag->target ? *drag->target : snapshot.position;
}

std::string Player::State::timestamp() const {
  const bool hours = snapshot.format.duration >= std::chrono::hours(1);
  const auto format = [hours](Time time) {
    const auto two = [](auto n) { return (n < 10 ? "0" : "") + std::to_string(n); };
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(time).count();
    const auto prefix = hours ? two(seconds / 3600) + ":" : "";
    return prefix + two(seconds / 60 % 60) + ":" + two(seconds % 60);
  };
  return format(position()) + " / " + format(snapshot.format.duration);
}

} // namespace cgpui::media
