#include "playback.hpp"

#include "cgpui/app/window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace lab::studio {
using namespace cgpui;
using cgpui::media::Phase;
using cgpui::media::Player;

cgpui::media::Playback Playback::status() const {
  return session_ ? session_->status() : cgpui::media::Playback{.muted = true, .volume = 0};
}

std::size_t Playback::uploads() const {
  return previous_uploads_ + (player_ ? player_->uploads() : 0);
}

bool Playback::ticking() const { return player_ && player_->refresh_scheduled(); }

void Playback::hide(const ViewContext& cx) {
  if (!visible_ || owner_ != cx.window_runtime_id) return;
  visible_ = false;
  player_->cancel_refresh(cx);
  // An empty layout disables old accessibility actions and cancels a seek
  // preview against the original capture owner, without committing it.
  (void)player_->layout({}, cx);
  // pause() atomically consumes the current play intent, even before the
  // worker has published Phase::playing. Repeated hide() must preserve it.
  resume_ = session_->pause();
}

const char* Playback::hint() const {
#if (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  if (file_.empty()) return "Set CGPUI_MEDIA_FILE to a local DIB/MJPG AVI";
#else
  if (file_.empty()) return "Set CGPUI_MEDIA_FILE to a local video";
#endif
  if (!session_ && !decoder_) return "Video playback is unavailable on this platform";
  return "Enlarge the video pane to 430 × 240";
}

bool Playback::append(Rect bounds, WidgetTreeBuilder& builder, const ViewContext& cx, bool focus) {
  const auto unavailable = [&] {
    builder.add(builder.root(), WidgetNode{.name = hint(), .bounds = bounds});
    return false;
  };
  if (file_.empty() || (!session_ && !decoder_)) return unavailable();
  if (player_ && owner_ != cx.window_runtime_id) {
    // The Dock host normally hides first. Also tolerate direct transfer
    // and an owner that was already destroyed during window retirement.
    if (visible_) Window(cx.runtime, owner_).with_context([&](const ViewContext& old) { hide(old); });
    player_->cancel_refresh(cx);
    previous_uploads_ += player_->uploads();
    player_.reset(); // old callbacks expire; the new renderer needs its own upload
  }
  if (!session_) {
    session_ = std::make_unique<cgpui::media::MediaSession>(std::move(decoder_), std::move(output_));
    session_->set_muted(true);
    session_->set_volume(0);
  }
  if (!player_) {
    owner_ = cx.window_runtime_id;
    player_ = std::make_unique<Player>(ImageAssetId{0x53545601}, *session_, Player::AudioControls::disabled);
  }
  if (!player_->layout(bounds, cx)) {
    hide(cx);
    return unavailable();
  }
  if (!visible_) {
    visible_ = true;
    if (player_->playback().phase == Phase::closed) session_->open(file_);
    else if (std::exchange(resume_, false)) session_->play();
    (void)player_->layout(bounds, cx);
  }
  player_->append_elements(builder, builder.root(), focus);
  player_->update_refresh(cx);
  return true;
}

void Playback::paint(PaintList& list, Rect bounds, const WorkbenchTheme& theme) {
  if (visible_) return player_->paint(list, theme);
  if (bounds.size.width <= 0 || bounds.size.height <= 0) return;
  list.push_clip(bounds);
  list.fill_text({{bounds.origin.x + 12, bounds.origin.y + 12}, {370, 24}}, theme.text_muted,
                 hint(), theme.font, theme.font_size);
  list.pop_clip();
}

EventResult Playback::event(const PlatformEvent& event, const ViewContext& cx) {
  if (!visible_ || owner_ != cx.window_runtime_id) return EventResult::unhandled();
  return player_->handle_event(event, cx);
}

} // namespace lab::studio
