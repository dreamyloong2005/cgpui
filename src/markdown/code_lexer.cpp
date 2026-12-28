#include "code_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;

bool keyword(View word, bool cpp) {
  if (!cpp) return word == "true" || word == "false" || word == "null";
  static constexpr View words[]{
      "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break",
      "case", "catch", "char", "char16_t", "char32_t", "char8_t", "class", "co_await", "co_return",
      "co_yield", "compl", "concept", "const", "const_cast", "consteval", "constexpr", "constinit",
      "continue", "decltype", "default", "delete", "do", "double", "dynamic_cast", "else", "enum",
      "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline",
      "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq", "nullptr",
      "operator", "or", "or_eq", "private", "protected", "public", "register", "reinterpret_cast",
      "requires", "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast",
      "struct", "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef",
      "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t",
      "while", "xor", "xor_eq"};
  static_assert(std::ranges::is_sorted(words));
  return std::ranges::binary_search(words, word);
}

char at(View line, std::size_t i) { return i < line.size() ? line[i] : '\0'; }
bool decimal(char c) { return c >= '0' && c <= '9'; }

// Treat non-ASCII bytes as part of the same identifier, never a boundary
// between an ASCII keyword and a continuation of a UTF-8 name.
bool name(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
         decimal(c) || static_cast<unsigned char>(c) >= 128;
}

bool number(View line, std::size_t& i, bool cpp) {
  if (line[i] == '-') ++i;
  const auto prefix = line.substr(i, 2);
  const bool hex = cpp && (prefix == "0x" || prefix == "0X");
  const bool binary = cpp && (prefix == "0b" || prefix == "0B");
  if (hex || binary) i += 2;
  const auto digits = [&](bool hexadecimal) {
    const auto digit = [&](char c) {
      if (binary) return c == '0' || c == '1';
      return decimal(c) || (hexadecimal && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')));
    };
    const auto start = i;
    while (digit(at(line, i))) {
      ++i;
      if (cpp && at(line, i) == '\'' && digit(at(line, i + 1))) ++i;
    }
    return i != start;
  };
  const bool leading_zero = !cpp && at(line, i) == '0' && decimal(at(line, i + 1));
  bool valid = digits(hex) && !leading_zero;
  if (!binary && at(line, i) == '.') {
    ++i;
    const bool fraction = digits(hex);
    valid = cpp ? valid || fraction : valid && fraction;
  }
  if (!binary && (at(line, i) == (hex ? 'p' : 'e') || at(line, i) == (hex ? 'P' : 'E'))) {
    ++i;
    if (at(line, i) == '+' || at(line, i) == '-') ++i;
    valid = digits(false) && valid;
  }
  if (cpp) while (View("uUlLfFzZ").contains(at(line, i))) ++i;
  if (!name(at(line, i))) return valid;
  while (name(at(line, i))) ++i;
  return false;
}

} // namespace

void lex_code(View line, CodeLanguage language, CodeState& state, std::vector<CodeSpan>* spans) {
  const bool cpp = language == CodeLanguage::cpp;
  if (!cpp) state.block_comment = false;
  if (language == CodeLanguage::plain || (!cpp && !spans)) return;

  for (std::size_t i = 0; i < line.size();) {
    const auto begin = i;
    const auto emit = [&](CodeToken token) {
      if (spans) spans->push_back({begin, i, token});
    };
    const char c = line[i], next = at(line, i + 1);
    if (state.block_comment || (cpp && c == '/' && next == '*')) {
      const auto end = line.find("*/", state.block_comment ? i : i + 2);
      state.block_comment = end == View::npos;
      i = state.block_comment ? line.size() : end + 2;
      emit(CodeToken::comment);
    } else if (cpp && c == '/' && next == '/') {
      i = line.size();
      emit(CodeToken::comment);
    } else if (c == '"' || (cpp && c == '\'')) {
      ++i;
      while (i < line.size()) {
        const char current = line[i++];
        if (current == c) break;
        if (current == '\\' && i < line.size()) ++i;
      }
      emit(CodeToken::literal);
    } else if (decimal(c) || ((cpp ? c == '.' : c == '-') && decimal(next))) {
      if (number(line, i, cpp)) emit(CodeToken::number);
    } else if (name(c)) {
      while (name(at(line, i))) ++i;
      if (spans && keyword(line.substr(begin, i - begin), cpp)) emit(CodeToken::keyword);
    } else {
      ++i;
    }
  }
}

} // namespace cgpui::markdown::detail
