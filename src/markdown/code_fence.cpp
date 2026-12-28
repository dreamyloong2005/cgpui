#include "code_fence_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;
constexpr std::size_t stride = 64;
constexpr std::size_t max_line = 16 * 1024;

CodeLanguage language(View info) {
  info.remove_prefix(std::min(info.size(), info.find_first_not_of(" \t")));
  const auto word = info.substr(0, info.find_first_of(" \t"));
  const auto matches = [&](View tag) {
    return std::ranges::equal(word, tag, {}, [](char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
    });
  };
  if (matches("cpp") || matches("c++")) return CodeLanguage::cpp;
  if (matches("json")) return CodeLanguage::json;
  return CodeLanguage::plain;
}

bool closes(View line, char marker, std::size_t length) {
  const auto left = line.find_first_not_of(' ');
  if (left > 3) return false;
  line = line.substr(left);
  line = line.substr(0, line.find_last_not_of(" \t") + 1);
  return line.size() >= length && line.find_first_not_of(marker) == View::npos;
}
} // namespace

std::vector<CodeSpan> CodeFence::tokens(const Document& doc, Block block, std::size_t row) {
  if (block.kind != BlockKind::fence || doc.line_start(row) <= block.begin ||
      doc.line_start(row) >= block.end) return {};
  const auto first = doc.line_at(block.begin) + 1;
  if (id_ != block.id) {
    const auto opener = doc.line(first - 1);
    const auto start = opener.find_first_not_of(' ');
    if (start > 3) return {};
    const auto suffix = opener.substr(start);
    id_ = block.id;
    marker_ = suffix.front();
    length_ = std::min(suffix.size(), suffix.find_first_not_of(marker_));
    language_ = language(suffix.substr(length_));
    checkpoints_.clear();
    next_ = 0;
    state_ = {};
  }
  if (language_ == CodeLanguage::plain) return {};
  const auto line = doc.line(row);
  if (doc.line_start(row + 1) >= block.end && closes(line, marker_, length_)) return {};
  std::vector<CodeSpan> spans;
  auto* output = line.size() <= max_line ? &spans : nullptr;
  if (language_ == CodeLanguage::json) {
    lex_code(line, language_, state_, output);
    return spans;
  }

  // Jumping into a C++ comment needs the preceding lines, not their
  // styles. Resume at the nearest known boundary, even on reverse scroll.
  const auto index = row - first;
  const auto checkpoint = std::min(index / stride, checkpoints_.size());
  if (next_ > index || next_ < checkpoint * stride) {
    next_ = checkpoint * stride;
    state_ = checkpoint ? checkpoints_[checkpoint - 1] : CodeState{};
  }
  for (; next_ <= index;) {
    lex_code(doc.line(first + next_), language_, state_, next_ == index ? output : nullptr);
    ++next_;
    if (next_ % stride == 0 && next_ / stride > checkpoints_.size())
      checkpoints_.push_back(state_);
  }
  return spans;
}

} // namespace cgpui::markdown::detail
