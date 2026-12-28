#pragma once

#include "cgpui/media/player.hpp"
#include "cgpui/ui/render.hpp"
#include "cgpui/ui/runtime_ids.hpp"

#include <filesystem>
#include <memory>

namespace lab::studio {

// One persistent transport, one window-local player at a time.
class Playback {
 public:
  explicit Playback(std::filesystem::path file);
  Playback(std::filesystem::path file, cgpui::media::OpenDecoder decoder, cgpui::media::OpenOutput output);

  void hide(const cgpui::ViewContext& cx);
  bool append(cgpui::Rect bounds, cgpui::WidgetTreeBuilder& builder, const cgpui::ViewContext& cx, bool focus);
  void paint(cgpui::PaintList& list, cgpui::Rect bounds, const cgpui::WorkbenchTheme& theme);
  cgpui::EventResult event(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);

  [[nodiscard]] cgpui::media::Playback status() const;
  [[nodiscard]] std::size_t uploads() const;
  [[nodiscard]] bool ticking() const;

 private:
  const char* hint() const;

  std::filesystem::path file_;
  cgpui::media::OpenDecoder decoder_;
  cgpui::media::OpenOutput output_;
  std::unique_ptr<cgpui::media::MediaSession> session_;
  std::unique_ptr<cgpui::media::Player> player_;
  cgpui::WindowRuntimeId owner_{};
  std::size_t previous_uploads_ = 0;
  bool visible_ = false, resume_ = false;
};

} // namespace lab::studio
