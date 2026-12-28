#pragma once

#include "table_layout_internal.hpp"
#include "cgpui/renderer/text/text_bidi_window.hpp"

#include <array>
#include <memory>
#include <optional>

namespace cgpui::markdown::detail {

// One bounded projection, shared by paint, hit testing and navigation.
struct WorkspaceRow {
  std::size_t offset = 0;
  std::uint64_t id = 0;
  std::size_t local = 0;
  std::string raw;
  Preview preview;
  float size = 14;
  std::array<float, 2> width{};
  std::array<bool, 2> bidi{};
  std::optional<TextBidiWindow> direction;
  std::optional<Size> literal_line;
  // Saved widths can cross a literal page. Only rows with cells use them.
  std::shared_ptr<TableLayout> table;
  std::vector<CellLayout> cells;
  float pan = 0;
  std::size_t slice = 0;
  bool literal = false, more = false, prefer_previous = false;

  bool keeps_window(std::size_t head, bool selecting, bool stationary, bool previous) const;
  std::span<const RichTextRun> runs(bool rich) const;
  TextMeasurement measure(bool rich, const WorkbenchTheme& theme, DpiScale scale) const;
  std::string_view text(bool rich) const;
  std::size_t display(std::size_t byte, bool rich) const;
  std::size_t source(std::size_t byte, bool rich) const;
  std::size_t column(std::size_t position) const;
  std::size_t in_cell(std::size_t column, std::size_t position) const;
};

} // namespace cgpui::markdown::detail
