#pragma once

#include "session.hpp"
#include "cgpui/devtools/preview.hpp"
#include "cgpui/devtools/selection.hpp"

namespace inspector {

class Panel final : public cgpui::View {
 public:
  explicit Panel(Session& session);
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(
      const cgpui::PlatformEvent& event, const cgpui::ViewContext& context) override;
  [[nodiscard]] std::optional<cgpui::NodeHandle> selected() const;

 private:
  void reset_command();
  void filter();
  void select_parent();
  void click(cgpui::Point point, cgpui::WindowRuntime& runtime);
  [[nodiscard]] bool layout_node(cgpui::NodeHandle node) const;
  [[nodiscard]] const cgpui::GridSample* grid_sample(cgpui::NodeHandle node) const;
  [[nodiscard]] const cgpui::FlexSample* flex_sample(cgpui::NodeHandle node) const;
  void select_flex_item(cgpui::Point logical);
  void paint_flex(cgpui::PaintList& list) const;
  void paint_grid(cgpui::PaintList& list) const;
  void details(cgpui::PaintList& list) const;
  void draw_details(cgpui::PaintList& list) const;
  void paint_timeline(cgpui::PaintList& list) const;
  void paint_edits(cgpui::PaintList& list) const;
  cgpui::EventResult edit_event(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);
  enum class FlexFocus { container, line, slot };
  FlexFocus flex_focus_ = FlexFocus::slot;
  std::size_t command_ = 0;

  Session& session_;
  std::shared_ptr<const cgpui::FrameSample> frame_;
  std::optional<cgpui::ImageAsset> image_;
  cgpui::devtools::Preview preview_;
  std::uint64_t device_ = 0;
  bool upload_ = false;
  bool live_ = false;
  std::string query_;
  std::string method_;
  std::vector<cgpui::NodeHandle> rows_;
  std::optional<cgpui::NodeHandle> selected_;
};

namespace layout {
inline constexpr cgpui::Rect timeline{{394, 16}, {86, 32}};
inline constexpr cgpui::Rect refresh{{490, 16}, {104, 32}};
inline constexpr cgpui::Rect change{{604, 16}, {110, 32}};
inline constexpr cgpui::Rect up{{724, 16}, {96, 32}};
inline constexpr cgpui::Rect edit{{710, 548}, {110, 32}};
inline constexpr cgpui::Rect canvas{{24, 80}, {488, 324}};
inline constexpr cgpui::Rect rows{{548, 132}, {260, 108}};
inline constexpr float row_height = 36;
} // namespace layout
} // namespace inspector
