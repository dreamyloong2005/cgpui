#pragma once

#include "output_picker.hpp"

namespace lab::media {

class Scene final : public cgpui::View {
 public:
  Scene(std::filesystem::path file, cgpui::media::OpenDecoder decoder, cgpui::media::OpenOutput audio,
        OutputSource outputs = {});
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;
  [[nodiscard]] bool ticking() const;
  [[nodiscard]] std::optional<bool> outputs_ready() const;

  cgpui::media::MediaSession session;
  cgpui::media::Player player;
  bool ready = false;

 private:
  cgpui::EventResult display_key(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);
  std::shared_ptr<OutputPicker> picker_;
  std::shared_ptr<OutputMonitor> monitor_;
  bool fullscreen_ = false, restore_maximized_ = false;
  std::string name_;
  cgpui::WorkbenchTheme theme_;
  bool first_ = true;
};

} // namespace lab::media
