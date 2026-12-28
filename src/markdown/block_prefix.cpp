#include "block_prefix_internal.hpp"
#include "document_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;

std::size_t skip_space(View line, std::size_t at) {
  while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) ++at;
  return at;
}
} // namespace

bool exposes_fence(const Document& doc, std::size_t caret) {
  const auto tail = doc.source().substr(caret);
  if (!tail.starts_with("~~~") && !tail.starts_with("```")) return false;
  const auto row = doc.line_at(caret);
  const auto start = doc.line_start(row);
  const auto line = doc.line(row);
  const auto prefix = block_prefix(line, doc.block_at(start)->kind);
  return prefix && !prefix->indent && prefix->content == caret - start &&
         (prefix->list || prefix->first_end == prefix->content) && opens_fence(line.substr(caret - start));
}

std::optional<BlockPrefix> block_prefix(View line, BlockKind kind) {
  if (kind != BlockKind::list && kind != BlockKind::quote) return {};
  auto start = skip_space(line, 0);
  std::size_t indent = 0;
  if (kind == BlockKind::quote) {
    if (start == line.size() || line[start] != '>') return {};
    const auto outer = start;
    do {
      indent = start + 1;
      start = skip_space(line, indent);
      if (indent < start) ++indent; // Only one space belongs to the quote.
    } while (start < line.size() && line[start] == '>');
    if (!list_marker(line.substr(start)))
      return BlockPrefix{0, outer, outer, skip_space(line, outer + 1), start};
  }
  const auto digits = list_marker(line.substr(start));
  if (!digits) return {};
  const auto marker = start + *digits;
  const auto first = skip_space(line, marker + 1);
  BlockPrefix prefix{indent, start, marker, first, first, true};
  const auto box = line.substr(first, 3);
  if ((box == "[ ]" || box == "[x]" || box == "[X]") &&
      (first + 3 == line.size() || skip_space(line, first + 3) > first + 3)) {
    prefix.task = true;
    prefix.content = skip_space(line, first + 3);
  }
  return prefix;
}

} // namespace cgpui::markdown::detail
