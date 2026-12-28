#include "heading_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;

std::size_t skip(View text, std::size_t at, View chars) {
  const auto next = text.find_first_not_of(chars, at);
  return next == View::npos ? text.size() : next;
}

std::size_t body_end(View trimmed) {
  if (!trimmed.ends_with('#')) return trimmed.size();
  const auto last = trimmed.find_last_not_of('#');
  if (last == View::npos) return 0;
  // C#, escaped hashes and a run attached to a word are literal.
  if (trimmed[last] != ' ' && trimmed[last] != '\t') return trimmed.size();
  return trimmed.find_last_not_of(" \t", last) + 1;
}
} // namespace

Heading heading_parts(View line) {
  const auto marker = skip(line, 0, " \t");
  const auto after = skip(line, marker, "#");
  const auto begin = skip(line, after, " \t");
  const auto body = line.substr(begin);
  const auto trimmed = body.substr(0, body.find_last_not_of(" \t") + 1);
  return {marker, after - marker, begin, begin + body_end(trimmed), begin + trimmed.size()};
}

bool has_closing_hashes(View body) {
  const auto trimmed = body.substr(0, body.find_last_not_of(" \t") + 1);
  return body_end(trimmed) != trimmed.size();
}

} // namespace cgpui::markdown::detail
