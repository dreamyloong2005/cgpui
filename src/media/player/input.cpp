#include "player_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::media {

bool Player::State::enabled(Control control) const {
  if (!ready || snapshot.phase == Phase::closed || snapshot.phase == Phase::opening) return false;
  if (snapshot.phase == Phase::suspending || snapshot.phase == Phase::suspended) return false;
  if (snapshot.phase == Phase::failed) return control == Control::output && snapshot.output_lost;
  if (control == Control::output)
    return snapshot.format.channels && (snapshot.phase == Phase::playing || snapshot.phase == Phase::paused);
  if (control == Control::mute || control == Control::volume)
    return audio_controls == AudioControls::enabled && snapshot.format.channels != 0;
  if (control == Control::speed) return snapshot.rate_supported;
  if (control == Control::reveal) return !controls_visible();
  if (control == Control::captions) return track && snapshot.source == track_source;
  return control == Control::play || snapshot.format.duration > Time::zero();
}

bool Player::State::activate(Control control) {
  if (!enabled(control) || drag) return false;
  const auto now = session.status();
  if (now.generation != snapshot.generation || now.source != snapshot.source) return false;
  if (control == Control::output) return session.reopen_output();
  if (control == Control::play) return now.wants_play ? session.pause() : session.play();
  if (control == Control::reveal) {
    revealed = true;
    return true;
  }
  if (control == Control::speed) {
    for (float rate : {0.5F, 0.75F, 1.0F, 1.25F, 1.5F, 2.0F})
      if (rate > now.rate) return session.set_rate(rate);
    return session.set_rate(0.5F);
  }
  if (control == Control::captions) {
    show_captions = !show_captions;
    return true;
  }
  if (control != Control::mute) return false;
  session.set_muted(!now.muted);
  return true;
}

void Player::State::update_drag(float x) {
  if (!std::isfinite(x)) return;
  const auto track = drag->control == Control::seek ? seek : volume;
  const auto ratio = std::clamp((static_cast<double>(x) - track.origin.x) / track.size.width, 0.0, 1.0);
  if (drag->control == Control::volume) session.set_volume(static_cast<float>(ratio));
  else drag->target = Time(std::llround(ratio * snapshot.format.duration.count()));
}

void Player::State::end_drag(bool cancel, const WindowRuntimeContext* cx) {
  const auto saved = *drag;
  drag.reset();
  if (cx) cx->release_pointer(element);
  if (session.status().generation != snapshot.generation) return;
  if (!cancel && saved.target) session.seek(*saved.target);
  if (cancel && saved.control == Control::volume) session.set_volume(saved.saved_volume);
}

EventResult Player::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  using Control = State::Control;
  auto& s = *state_;
  if (!s.ready) return EventResult::unhandled();
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const bool left = button && button->button == MouseButton::left;
  if (s.drag) {
    const auto* focus = std::get_if<WindowFocused>(&event);
    const auto* capture = std::get_if<PointerCaptureChanged>(&event);
    const auto* move = std::get_if<PointerMoved>(&event);
    const bool cancel = s.session.status().generation != s.snapshot.generation ||
        (focus && !focus->focused) || (capture && !capture->captured) ||
        (key && key->action == KeyAction::pressed && key->key_code == 27);
    const bool finish = left && !button->pressed;
    if (!cancel && !move && !finish) return EventResult::unhandled();
    if (!cancel) s.update_drag(move ? move->position.x : button->position.x);
    if (cancel || finish) s.end_drag(cancel, &cx);
  } else if (left && button->pressed && contains(s.bounds, button->position)) {
    const auto at = button->position;
    cx.request_keyboard_focus(s.element);
    if (!s.controls_visible()) s.activate(Control::reveal);
    else if (s.immersive && s.snapshot.format.width && at.y < s.seek.origin.y - 8) s.revealed = false;
    else if (contains(s.play, at)) s.activate(s.primary());
    else if (contains(s.mute, at)) s.activate(Control::mute);
    else if (contains(s.speed, at)) s.activate(Control::speed);
    else if (s.track && contains(s.captions, at)) s.activate(Control::captions);
    else if (contains(s.seek, at) || contains(s.volume, at)) {
      const auto control = contains(s.seek, at) ? Control::seek : Control::volume;
      const auto current = s.session.status();
      if (s.enabled(control) && current.generation == s.snapshot.generation) {
        s.drag = State::Drag{control, current.volume, {}};
        s.update_drag(at.x);
        cx.capture_pointer(s.element);
      }
    }
  } else if (key && key->action == KeyAction::pressed && s.element.value &&
             cx.input_state().keyboard_focus_element_owner == s.element &&
             !key->modifiers.alt && !key->modifiers.control && !key->modifiers.super) {
    if (s.session.status().generation != s.snapshot.generation) return EventResult::unhandled();
    const auto code = key->key_code;
    if (code == 'O') {
      if (key->repeated || key->modifiers.shift || !s.activate(Control::output)) return EventResult::unhandled();
    } else if (code == 32 || code == 'M' || code == 'R' || code == 'C') {
      const auto control = code == 32 ? s.primary() : code == 'M' ? Control::mute :
                           code == 'R' ? Control::speed : Control::captions;
      if (key->repeated || !s.activate(control)) return EventResult::unhandled();
    } else if ((code == 38 || code == 40) && s.enabled(Control::volume)) {
      s.session.set_volume(s.session.status().volume + (code == 38 ? 0.05F : -0.05F));
    } else if ((code == 36 || code == 37 || code == 39) && s.enabled(Control::seek)) {
      const auto p = s.session.status();
      const auto target = p.position + std::chrono::seconds(code == 37 ? -1 : 1);
      s.session.seek(code == 36 ? Time{} : std::clamp(target, Time{}, p.format.duration));
    } else return EventResult::unhandled();
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::media
