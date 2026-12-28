#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace cgpui::markdown::detail {

enum class CodeLanguage { plain, cpp, json };
enum class CodeToken { keyword, literal, number, comment };

struct CodeSpan {
  std::size_t begin, end;
  CodeToken token;
  bool operator==(const CodeSpan&) const = default;
};

struct CodeState {
  bool block_comment = false;
};

// One physical line, without its line ending. Offscreen lines only need
// the exit state; a null destination must not materialize any tokens.
void lex_code(std::string_view line, CodeLanguage language, CodeState& state,
              std::vector<CodeSpan>* spans);

} // namespace cgpui::markdown::detail
