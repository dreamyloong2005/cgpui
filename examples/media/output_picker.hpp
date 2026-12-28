#pragma once

#include "output_monitor.hpp"
#include "cgpui/media/player.hpp"
#include "cgpui/ui/view.hpp"

namespace lab::media {

// A list update can change labels and ordering but never playback routing.
class OutputPicker final : public std::enable_shared_from_this<OutputPicker> {
 public:
  OutputPicker(cgpui::media::MediaSession& session, cgpui::media::OpenOutput system, NamedOutput open);
  bool update(DeviceList list);
  [[nodiscard]] std::optional<bool> available() const;
  void layout(cgpui::WidgetTreeBuilder& builder, cgpui::Size size,
              const cgpui::media::Playback& playback, bool visible);
  void paint(cgpui::PaintList& list, const cgpui::WorkbenchTheme& theme) const;
  bool handle(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);

 private:
  bool advance(std::uint64_t generation);
  void refresh_label();
  cgpui::media::MediaSession& session_;
  cgpui::media::OpenOutput system_;
  NamedOutput open_;
  DeviceList choices_;
  cgpui::media::OutputDevice selected_{"", "System default"};
  std::string display_ = "Scanning outputs...";
  cgpui::Rect bounds_{};
  std::uint64_t generation_ = 0, revision_ = 0;
  bool enabled_ = false;
};

} // namespace lab::media
