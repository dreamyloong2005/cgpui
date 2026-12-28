#pragma once

#include "cgpui/markdown/document.hpp"
#include "editor_emphasis_internal.hpp"
#include "line_window_internal.hpp"

namespace cgpui::markdown::detail {

constexpr std::size_t inline_line_limit = 64 * 1024;

// A borrowed whole fragment. The parser needs the surrounding text even
// when a selection starts halfway through the first or last line.
struct InlineScope {
  std::size_t row;
  BlockKind kind;
  std::size_t offset;
  std::string_view body;

  [[nodiscard]] bool accepts(const Document& doc, const InlineChange& change) const;
};

[[nodiscard]] std::optional<InlineScope> inline_scope(const Document& doc, std::size_t row,
                                                      std::size_t position, bool multiline);
[[nodiscard]] bool nested_marker(std::string_view line);

} // namespace cgpui::markdown::detail
