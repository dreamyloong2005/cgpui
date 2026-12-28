#pragma once

#include "cgpui/markdown/workspace.hpp"
#include "code_fence_internal.hpp"
#include "line_window_internal.hpp"
#include "search_panel_internal.hpp"
#include "workspace_visual_internal.hpp"
#include "cgpui/renderer/text/text_bidi_navigation.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_input_state.hpp"
#include "cgpui/ui/text_composition_layout.hpp"

#include <array>

namespace cgpui::markdown {

struct Workspace::State {
  static constexpr float pitch = 27, inset = 12;
  using Row = detail::WorkspaceRow;

  Editor editor;
  TableSizing table_sizing = TableSizing::full;
  detail::CodeFence code;
  detail::LineCheckpoints projection_checkpoints;
  std::array<ElementId, 2> ids{};
  std::array<Rect, 2> panes{};
  std::vector<Row> rows;
  std::size_t cached_top = 0, cached_lines = 0, last_head = 0, drag_anchor = 0;
  std::size_t top = 0, capacity = 0, projected = 0, measured_cells = 0, active_column = 0;
  Rect draft_bounds{};
  bool ready = false, reveal = true, rich = false, focused = false;
  bool selecting = false, installed_ime = false, discard_commit = false;
  bool clipboard_busy = false;
  std::optional<ImeComposition> preedit;
  std::shared_ptr<detail::SearchPanel> search = std::make_shared<detail::SearchPanel>(editor, preedit);
  WorkbenchTheme theme;
  TextShapingBackend backend = TextShapingBackend::native;
  DpiScale scale;
  std::array<float, 2> scroll{};
  std::optional<Rect> caret;
  detail::WorkspaceCaret visual;
  std::optional<TextBidiNavigation> wide_order;
  std::uint64_t wide_revision = 0;
  std::size_t wide_base = 0;
  std::optional<TextCompositionLayout> draft;
  void make_draft(const Row& row, std::string_view text, std::size_t anchor, std::size_t head);
  Rect line_rect(std::size_t index, bool preview) const;
  void project();
  Row project_row(std::size_t line, Block block, Row* cached);
  void reuse_table_page(std::size_t count);
  void layout_tables(const std::vector<Row>& previous);
  static TextVisualCaret line_hit(Rect rect, const TextMeasurement& line, Point p);
  TextVisualCaret hit_table(std::size_t index, Point p) const;
  void place_table(std::size_t index);
  void paint_table(PaintList&, const WorkbenchTheme&, std::size_t index, bool focus, bool current);
  static Rect line_caret(Rect rect, const TextMeasurement& line, std::size_t byte, TextCaretAffinity affinity);
  const Row& navigation_row(std::size_t line, Row& scratch);
  bool select_visual(std::size_t at, TextCaretAffinity affinity, bool extend);
  bool try_visual_stop(const detail::VisualField& field, TextVisualCaret stop, bool extend);
  std::optional<bool> enter_visual(const detail::VisualField& target, bool right, bool extend, bool reordered);
  std::optional<bool> cross_visual(std::size_t line, bool right, bool extend, bool reordered);
  void index_wide(std::size_t line);
  std::optional<bool> move_wide(std::size_t line, bool right, bool extend);
  std::optional<bool> enter_wide(std::size_t line, bool right, bool extend, bool reordered);
  std::optional<bool> move_visual(bool right, bool extend);
  void paint_selection(PaintList& list, Rect rect, std::string_view text, float size,
                       std::size_t a, std::size_t b, Color ink, std::span<const RichTextRun> runs,
                       const TextMeasurement* measured = nullptr) const;
  void place();
  void cancel_composition();
  void choose(Point p, bool extend);
  std::optional<detail::LineWindow> destination(bool label = false) const;
  void exit_table_range();
  static ViewInputState live_input(const WindowRuntimeContext& cx);
  bool range_key(const KeyboardKey& event);
  bool clipboard_key(const KeyboardKey& event, const WindowRuntimeContext& cx);
  bool paste(std::string_view text);
  void paint_source_range(PaintList& list, std::size_t index, const TableRange& range, Color ink,
                          bool rich, const TextMeasurement* measured) const;
  bool key(const KeyboardKey& event, const WindowRuntimeContext& cx);
  bool heading_edge(bool enter);
  bool input(const PlatformEvent& event, const WindowRuntimeContext& cx);
  bool pointer(const PlatformEvent& event, const WindowRuntimeContext& cx);
};
} // namespace cgpui::markdown
