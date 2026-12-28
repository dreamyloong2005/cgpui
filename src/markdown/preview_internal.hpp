#pragma once

#include "code_internal.hpp"
#include "cgpui/markdown/document.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui::markdown::detail {

[[nodiscard]] bool reordered(const TextMeasurement& line);

struct PreviewCell {
  std::size_t begin, end; // Display bytes, excluding the generated separator.
  std::size_t right, pipe; // End of visible content vs. end of padded source field.
};

// Local source bytes, not a resolved path or permission to fetch content.
struct PreviewDestination {
  std::size_t opener, label, begin, end;
};

struct Preview {
  std::string text;
  std::vector<RichTextRun> runs;
  // One local source offset per displayed byte, plus the right boundary
  // of the final visible token. Generated markers map to their opener.
  std::vector<std::size_t> bytes;
  // Fenced code has identity byte mapping; both panes can use these runs.
  bool shared_code = false;
  bool code_background = false;
  std::vector<PreviewCell> cells;
  std::vector<PreviewDestination> destinations;
  bool rule = false;
  unsigned heading_level = 0;
};

// Offscreen sizing needs only the projected text and runs changing its font.
struct TableLabel {
  std::string text;
  std::vector<RichTextRun> runs;
};

[[nodiscard]] TableLabel table_label(std::string_view trimmed, const WorkbenchTheme& theme);
[[nodiscard]] Preview code_preview(std::string_view raw, std::span<const CodeSpan> tokens,
                                   const WorkbenchTheme& theme);
[[nodiscard]] Preview preview(std::string_view raw, BlockKind kind, bool first,
                              bool last, const WorkbenchTheme& theme, bool alignment = false);

} // namespace cgpui::markdown::detail
