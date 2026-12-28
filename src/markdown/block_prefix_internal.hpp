#pragma once

#include "cgpui/markdown/document.hpp"

namespace cgpui::markdown::detail {

// Line-relative byte offsets. Only call for lines already classified by
// the block scanner: a marker inside a fence or table remains literal.
struct BlockPrefix {
  std::size_t indent;      // start of list indentation after optional quotes
  std::size_t start;       // list marker or first quote
  std::size_t punctuation; // after any ordered-list digits
  std::size_t first_end;   // after the first marker and its spacing
  std::size_t content;     // after all quote levels or the task box
  bool list = false, task = false;
};

[[nodiscard]] bool exposes_fence(const Document& doc, std::size_t caret);
[[nodiscard]] std::optional<BlockPrefix> block_prefix(std::string_view line, BlockKind kind);
[[nodiscard]] std::optional<std::string> next_marker(std::string_view line, const BlockPrefix& prefix);

} // namespace cgpui::markdown::detail
