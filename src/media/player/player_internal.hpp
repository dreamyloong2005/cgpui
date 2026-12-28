#pragma once

#include "cgpui/media/player.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_ids.hpp"

namespace cgpui::media {

struct Player::State {
  enum class Control { play, seek, mute, volume, speed, captions, reveal, output };
  struct Drag {
    Control control;
    float saved_volume;
    std::optional<Time> target;
  };

  MediaSession& session;
  AudioControls audio_controls;
  Playback snapshot;
  ElementId element{};
  Rect bounds{}, stage{}, video{}, play{}, seek{}, mute{}, volume{};
  Rect speed{}, captions{}, subtitle_area{};
  std::shared_ptr<const Subtitles> track;
  std::uint64_t track_source = 0;
  bool show_captions = false;
  bool immersive = false, revealed = false;
  ImageAsset image{};
  bool ready = false, pending = false;
  std::size_t uploads = 0;
  std::optional<Drag> drag;
  TimerId timer{};
  unsigned timer_delay = 0;

  State(ImageAssetId id, MediaSession& owner, AudioControls controls);
  unsigned refresh_delay() const;
  static void arm(const std::shared_ptr<State>& self, const WindowRuntimeContext& cx);
  Control primary() const;
  const char* primary_label(bool accessible) const;
  const char* mute_label() const;
  std::string speed_label() const;
  void draw_subtitle(PaintList& list, const WorkbenchTheme& theme, std::string_view text) const;
  bool layout(Rect region, const WindowRuntimeContext* cx);
  bool controls_visible() const;
  bool enabled(Control control) const;
  bool activate(Control control);
  void update_drag(float x);
  void end_drag(bool cancel, const WindowRuntimeContext* cx);
  Time position() const;
  std::string timestamp() const;
  void draw_video(PaintList& list);
  void draw_waveform(PaintList& list, Rect area, const WorkbenchTheme& theme) const;
};

} // namespace cgpui::media
