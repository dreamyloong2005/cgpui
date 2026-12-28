#include "flex_css_internal.hpp"

namespace cgpui::flex_css {
namespace {

// A sign() that still depends on a relative length is symbolic at
// specified-value time. CSS Values serializes products inside sums in
// parentheses, with the numeric leaf before the unresolved function.
std::size_t argument_end(std::string_view text, std::size_t open) {
  int depth = 0;
  for (auto i = open; i < text.size(); ++i) {
    if (text[i] == '(') ++depth;
    else if (text[i] == ')' && --depth == 0) return i + 1;
  }
  return text.size();
}

bool leaf(char c) {
  return (c >= '0' && c <= '9') || c == '.' || c == '%' || (c >= 'a' && c <= 'z');
}

} // namespace

std::string expression_text(Cursor& in) {
  auto text = grid_css::math_text(in);
  for (std::size_t i = 0; (i = text.find("sign(", i)) != text.npos;) {
    auto start = i;
    auto end = argument_end(text, i + 4);
    auto term = text.substr(i, end - i);
    if (text.substr(end, 3) == " * ") {
      auto leaf_start = end + 3;
      if (leaf_start >= text.size() || !leaf(text[leaf_start])) { i = end; continue; }
      end = leaf_start;
      while (end < text.size() && leaf(text[end])) ++end;
      term = text.substr(leaf_start, end - leaf_start) + " * " + term;
    } else if (i >= 3 && text.substr(i - 3, 3) == " * ") {
      start = i - 3;
      while (start && leaf(text[start - 1])) --start;
      term = text.substr(start, end - start);
    } else { i = end; continue; }
    if ((start && text[start - 1] == ' ') || (end < text.size() && text[end] == ' '))
      term = "(" + term + ")";
    text.replace(start, end - start, term);
    i = start + term.size();
  }
  return text;
}

} // namespace cgpui::flex_css
