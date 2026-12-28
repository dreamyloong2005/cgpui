#pragma once

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/view.hpp"

#include <cstdint>
#include <string>

namespace lab::pdf {

// Standalone host policy: the reader supplies metadata but never launches a URL.
class LinkPrompt {
 public:
  void layout(cgpui::pdf::Reader& reader, cgpui::WidgetTreeBuilder& builder,
              const cgpui::ViewContext& cx, const cgpui::WorkbenchTheme& theme);
  void paint(cgpui::PaintList& list, const cgpui::WorkbenchTheme& theme);
  bool input(cgpui::pdf::Reader& reader, const cgpui::PlatformEvent& event,
             const cgpui::ViewContext& cx);
  [[nodiscard]] bool active() const;

 private:
  enum class Mode { closed, picking, missed, inspected, failed };
  enum class Press { none, cancel, open };
  Mode mode_ = Mode::closed;
  Press pressed_ = Press::none;
  std::uint64_t generation_ = 0;
  cgpui::ElementId owner_{};
  cgpui::Rect viewport_{}, panel_{}, heading_{}, address_{}, cancel_{}, open_{};
  std::string status_, url_;
  bool painted_ = false;

  bool current(const cgpui::pdf::ReaderStatus& status, const cgpui::ViewContext& cx) const;
  void dismiss(cgpui::pdf::Reader& reader);
  void confirm(cgpui::pdf::Reader& reader, const cgpui::ViewContext& cx);
  void click(cgpui::pdf::Reader& reader, const cgpui::PointerButton& button,
             const cgpui::ViewContext& cx);
};

} // namespace lab::pdf
