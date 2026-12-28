#pragma once

#include "workspace_row_internal.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

namespace cgpui::markdown::detail {

// Affinity is a property of a projected caret, never document history.
struct WorkspaceCaret {
  std::uint64_t revision = 0;
  std::size_t anchor = 0, head = 0;
  bool rich = false;
  TextCaretAffinity end = TextCaretAffinity::downstream;

  bool matches(const Editor&, bool preview) const;
  TextCaretAffinity affinity(const Editor&, bool preview) const;
  void remember(const Editor&, bool preview, TextCaretAffinity value);
};

// A row or one table field, without the generated inter-column separators.
struct VisualField {
  const WorkspaceRow& row;
  bool rich;
  std::size_t column;

  bool table() const;
  bool contains(std::size_t position) const;
  bool reordered() const;
  std::string_view text() const;
  TextMeasurement measure(const WorkbenchTheme&, DpiScale) const;
  std::size_t display(std::size_t position) const;
  std::optional<std::size_t> source(TextVisualCaret stop) const;
  std::size_t pointer_source(const TextMeasurement& line, TextVisualCaret hit) const;
};

} // namespace cgpui::markdown::detail
