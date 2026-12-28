#pragma once

#include "code_internal.hpp"
#include "cgpui/markdown/document.hpp"

namespace cgpui::markdown::detail {

// Retain only lexer state, never source views or styled rows. Relative
// line numbers survive edits to earlier blocks that move the whole fence.
class CodeFence {
 public:
  [[nodiscard]] std::vector<CodeSpan> tokens(const Document& doc, Block block, std::size_t row);

 private:
  std::uint64_t id_ = 0;
  CodeLanguage language_ = CodeLanguage::plain;
  char marker_ = 0;
  std::size_t length_ = 0;
  std::vector<CodeState> checkpoints_;
  std::size_t next_ = 0;
  CodeState state_;
};

} // namespace cgpui::markdown::detail
