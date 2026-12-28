#pragma once

#include "preview_internal.hpp"
#include "cgpui/markdown/editor.hpp"

namespace cgpui::markdown::detail {

struct CellLayout {
  float width = 0;
  bool bidi = false;
  std::vector<RichTextRun> runs;
};

struct TableColumn {
  static constexpr float padding = 10;
  float left = 0, width = 36;
  TableAlignment alignment = TableAlignment::automatic;

  float end() const;
  Rect slot(Rect line) const;
  Rect text_rect(Rect line, float advance) const;
};

// One set of logical column stops per visible table. Do not retain
// physical line numbers or source views across edits in preceding blocks.
struct TableLayout {
  explicit TableLayout(std::string_view rule);
  std::vector<TableColumn> columns;
  // Returns true if another pass over the column stops is needed.
  bool include(std::span<const CellLayout> cells);
  void include(std::string_view raw, const WorkbenchTheme& theme, DpiScale scale, std::size_t& measured);
  void finish();
};

[[nodiscard]] std::string_view cell_text(const Preview& row, std::size_t i);
[[nodiscard]] std::vector<CellLayout> measure_cells(const Preview& row, const WorkbenchTheme& theme,
                                                   DpiScale scale, std::size_t& measured);
} // namespace cgpui::markdown::detail
