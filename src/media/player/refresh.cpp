#include "player_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::media {
using namespace std::chrono_literals;

bool Player::refresh_scheduled() const { return state_->timer.value != 0; }

void Player::cancel_refresh(const WindowRuntimeContext& cx) {
  if (refresh_scheduled()) (void)cx.runtime.cancel_timer(std::exchange(state_->timer, TimerId{}));
}

void Player::update_refresh(const WindowRuntimeContext& cx) {
  if (!state_->ready || !state_->snapshot.needs_poll()) return cancel_refresh(cx);
  if (refresh_scheduled() && state_->timer_delay != state_->refresh_delay()) cancel_refresh(cx);
  if (!refresh_scheduled()) State::arm(state_, cx);
}

unsigned Player::State::refresh_delay() const {
  return snapshot.phase == Phase::playing && !snapshot.format.width && !show_captions ? 50 : 16;
}

void Player::State::arm(const std::shared_ptr<State>& self, const WindowRuntimeContext& cx) {
  self->timer_delay = self->refresh_delay();
  self->timer = cx.schedule_timer(self->timer_delay, [weak = std::weak_ptr<State>(self)](const WindowRuntimeContext& frame) {
    const auto s = weak.lock();
    if (!s) return;
    s->timer = {};
    if (!s->ready) return;
    // Caption boundaries can fall inside a picture. Otherwise limit lone
    // playhead updates while still observing each new frame and any error.
    const auto interval = s->show_captions ? 0ms : 50ms;
    if (s->session.presentation_changed(s->snapshot, interval)) frame.request_render();
    else if (s->snapshot.needs_poll()) arm(s, frame);
  });
}

} // namespace cgpui::media
