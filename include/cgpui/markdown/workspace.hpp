#pragma once

#include "cgpui/markdown/editor.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

namespace cgpui::markdown {

enum class TableSizing { full, adaptive };

// Half-open source bytes relative to the current physical line.
struct SourceWindow {
  std::size_t begin, end, line_bytes;
};

// Two linked projections, a shared edit history and a local IME draft.
// Lines do not wrap. Only the visible page retains projections. Mutating
// the editor directly requires a new layout before input or painting.
class Workspace {
 public:
  Workspace();
  ~Workspace();
  [[nodiscard]] Editor& editor();
  [[nodiscard]] const Editor& editor() const;
  [[nodiscard]] std::size_t first_line() const;
  [[nodiscard]] std::size_t visible_lines() const;
  [[nodiscard]] std::size_t projected_lines() const; // Newly projected this layout.
  // Full (default) measures non-literal rows. Adaptive sizes tables over
  // 128 lines or 64 KiB from visible rows and a bounded header, growing
  // columns as needed. Relayout after switching modes.
  void set_table_sizing(TableSizing policy);
  // Includes offscreen measurements and empty cells, not alignment rules.
  [[nodiscard]] std::size_t measured_table_cells() const;
  // Set when the visible active row uses literal source in both panes.
  // The editor still owns and edits the entire line.
  [[nodiscard]] std::optional<SourceWindow> source_window() const;
  [[nodiscard]] bool preview_active() const;
  // The preview selection identifies one link or image in a visible row.
  // Ctrl/Cmd+Shift+P selects its destination in source, never opens it.
  [[nodiscard]] bool preview_has_destination() const;
  // Ctrl/Cmd+Shift+N selects the bracket contents in preview instead.
  [[nodiscard]] bool preview_has_label() const;
  [[nodiscard]] bool search_open() const;
  [[nodiscard]] bool search_focused(const WindowRuntimeContext& cx) const;
  // Includes a draft in either field of the find/replace panel.
  [[nodiscard]] bool composing() const;
  // A multi-editor host may drain the cancelled draft's terminal event
  // on its original window instead of asking this workspace to discard it.
  [[nodiscard]] bool take_cancelled_preedit();

  [[nodiscard]] bool layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme);
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  void sync_focus(const WindowRuntimeContext& cx);
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::markdown
