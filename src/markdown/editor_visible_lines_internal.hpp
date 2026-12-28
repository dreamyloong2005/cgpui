#pragma once

#include "editor_inline_scope_internal.hpp"

namespace cgpui::markdown::detail {

// The row is in the original document. A new continuation of a single
// row uses the same row number and a generated prefix instead.
struct BreakLine {
  std::size_t row;
  BlockKind kind;
  std::string_view prefix, body, suffix;
};

struct BrokenLines {
  std::string line;
  std::size_t caret;
};

struct RetainedLines {
  InlineScope first, last;
  std::string left, right;
};

[[nodiscard]] std::optional<RetainedLines> retain_selection(const Document& doc, std::size_t a, std::size_t b);
[[nodiscard]] bool merged_shape(const Document& doc, BreakLine part, InlineScope last, std::string_view line);
[[nodiscard]] BreakLine retained_line(const Document& doc, InlineScope scope, std::string_view body);
[[nodiscard]] std::optional<BrokenLines> join_lines(const Document& doc, BreakLine left, BreakLine right,
                                                    bool reopen);
[[nodiscard]] std::optional<BrokenLines> break_selection(const Document& doc, std::size_t a,
                                                         std::size_t b);
[[nodiscard]] std::optional<BrokenLines> merge_selection(const Document& doc, std::size_t a,
                                                         std::size_t b, std::string_view insert);

} // namespace cgpui::markdown::detail
