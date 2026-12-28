#pragma once

#include "link_prompt.hpp"
#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/search_field.hpp"
#include "cgpui/ui/tree_view.hpp"
#include "cgpui/ui/view.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace lab::pdf {

[[nodiscard]] std::filesystem::path environment(const std::filesystem::path& name);

class Scene final : public cgpui::View {
 public:
  Scene(std::filesystem::path input, std::filesystem::path library);
  Scene(std::filesystem::path input, cgpui::pdf::ProviderFactory factory);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::pdf::Reader reader;
  bool ready = false;

 private:
  cgpui::WorkbenchTheme theme_;
  LinkPrompt prompt_;
  bool first_ = true;

  // Standalone header controls. Studio embeds only reader, not this UI.
  static constexpr float search_min_width = 320;
  cgpui::SearchField field_;
  cgpui::ElementId field_id_{};
  cgpui::Rect field_box_{}, status_box_{};
  std::uint64_t generation_ = 0;
  std::string status_;
  bool searching_ = false, focus_field_ = false, field_focused_ = false;
  bool selecting_ = false, discard_commit_ = false, blurred_ = false;

  void install_controls(cgpui::WidgetTreeBuilder& builder, const cgpui::ViewContext& cx);
  void paint_search(cgpui::PaintList& list) const;
  void cancel_draft();
  bool drain_draft(const cgpui::PlatformEvent& event);
  void close_search(const cgpui::ViewContext& cx);
  bool search_input(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);
  bool search_pointer(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);

  cgpui::TreeView outline_tree_;
  cgpui::Rect outline_box_{};
  std::string outline_label_;
  bool outlining_ = false, focus_outline_ = false, clicking_ = false;
  void close_outline();
  void populate_outline();
  void install_outline(cgpui::WidgetTreeBuilder& builder, const cgpui::ViewContext& cx);
  void paint_outline(cgpui::PaintList& list) const;
  bool outline_input(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);

  struct Thumbnails {
    cgpui::ElementId id{};
    cgpui::Rect box{};
    float stride = 0;
    double scroll = 0;
    std::uint32_t first = 0, count = 0;
    std::optional<std::uint32_t> anchor;
    bool focus = true;
    cgpui::Rect row(std::uint32_t index) const;
  };
  std::optional<Thumbnails> thumbnails_;
  void close_thumbnails();
  void plan_thumbnails(cgpui::Size viewport);
  void install_thumbnails(cgpui::WidgetTreeBuilder& builder);
  void paint_thumbnails(cgpui::PaintList& list) const;
  bool thumbnail_input(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx);
};

} // namespace lab::pdf
