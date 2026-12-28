#pragma once

#include "cgpui/media/session.hpp"
#include "cgpui/renderer/renderer_types.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <string_view>

namespace cgpui::media {

class Subtitles;

// A window-local player. Reserve a unique nonzero image ID and keep the
// session alive until the player is destroyed. All UI calls are owner-thread.
class Player {
 public:
  // Hosts that own gain/mute policy can disable those controls on all
  // input paths. This does not configure the session or the output device.
  enum class AudioControls { enabled, disabled };
  Player(ImageAssetId image, MediaSession& session);
  Player(ImageAssetId image, MediaSession& session, AudioControls controls);
  ~Player();
  Player(const Player&) = delete;
  Player& operator=(const Player&) = delete;

  // Take one consistent snapshot during render. Minimum 430 x 240 logical.
  // Use the context overload in a live window to release cancelled capture.
  [[nodiscard]] bool layout(Rect bounds);
  [[nodiscard]] bool layout(Rect bounds, const WindowRuntimeContext& cx);
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  // Pixels are borrowed through submission. Requeue after renderer reset.
  void paint(PaintList& list, const WorkbenchTheme& theme);
  void request_upload();

  // Optional, for a window-local view. Call after layout on each render
  // and cancel before hiding. An unchanged poll does not redraw the host.
  void update_refresh(const WindowRuntimeContext& cx);
  void cancel_refresh(const WindowRuntimeContext& cx);
  [[nodiscard]] bool refresh_scheduled() const;

  // Fit video to the entire region and toggle the overlay by clicking the
  // picture. The host controls native fullscreen separately. Relayout after use.
  void set_immersive(bool enabled);

  // Attach after open(). Seeking keeps the track, reopening detaches it.
  // Pass null to clear. Call layout() before painting the new state.
  [[nodiscard]] bool set_subtitles(std::shared_ptr<const Subtitles> track);
  // Borrowed until the next layout, input or track change.
  [[nodiscard]] std::string_view subtitle() const;

  [[nodiscard]] const Playback& playback() const;
  [[nodiscard]] std::string state_label() const;
  [[nodiscard]] Rect video_bounds() const;
  [[nodiscard]] Rect seek_bounds() const;
  [[nodiscard]] Rect volume_bounds() const;
  [[nodiscard]] std::optional<Time> preview() const;
  [[nodiscard]] std::size_t uploads() const;

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui::media
