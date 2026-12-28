#pragma once

#include "cgpui/ui/search_field.hpp"
#include "cgpui/markdown/editor.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <array>
#include <memory>

namespace cgpui::markdown::detail {

class SearchPanel : public std::enable_shared_from_this<SearchPanel> {
 public:
  SearchPanel(Editor& editor, const std::optional<ImeComposition>& document_draft);
  static constexpr float height = 60;
  bool open = false;
  bool restore = false;

  void layout(Rect area, DpiScale scale, const WorkbenchTheme& theme);
  void append(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent);
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  bool composing() const;
  bool requesting_focus() const;
  std::optional<unsigned> field(std::optional<ElementId> owner) const;
  bool cancel();
  bool sync(std::optional<ElementId> owner, const WindowRuntimeContext& cx, bool& discard);
  bool handle(const PlatformEvent& event, const WindowRuntimeContext& cx, bool pane, bool& discard);
  void release(const WindowRuntimeContext& cx);

 private:
  enum Action : unsigned { previous, next, replace, all, close, count };
  void show(bool replacement);
  bool invoke(Action action);
  bool pointer(const PlatformEvent& event, const WindowRuntimeContext& cx, bool& discard);
  Editor& editor_;
  const std::optional<ImeComposition>& document_draft_;
  SearchField fields_[2];
  ElementId ids_[2]{};
  Rect bounds_, boxes_[2], buttons_[count];
  std::optional<unsigned> focused_, request_, dragging_;
  std::string status_;
};

} // namespace cgpui::markdown::detail
