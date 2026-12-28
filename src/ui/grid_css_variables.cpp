#include "cgpui/ui/grid_css_variables.hpp"

#include "grid_css_internal.hpp"

#include <map>

namespace cgpui {
namespace {

using namespace grid_css;

std::map<std::string, std::string_view> numeric_bindings(std::string_view source) {
  std::map<std::string, std::string_view> bindings;
  // Do not splice a trailing EOF comment into the caller's declaration.
  std::size_t last_end = 0;
  const auto tokens = tokenize(source, &last_end);
  Cursor in(tokens, source.size());
  while (!in.empty()) {
    if (in.accept(';')) continue;
    if (!in.at(Kind::ident) || !in.peek().text.starts_with("--") || in.peek().text.size() < 3)
      in.fail("expected a custom property name");
    const auto& key = in.next().text;
    in.expect(':');
    if (!in.at(Kind::number) && !in.at(Kind::dimension) && !in.at(Kind::percent))
      in.fail("expected a numeric variable");
    const auto start = in.next().offset;
    const auto end = in.empty() ? last_end : in.peek().offset;
    if (!bindings.emplace(key, source.substr(start, end - start)).second)
      in.fail("duplicate variable binding");
    if (!in.empty()) in.expect(';');
  }
  return bindings;
}

} // namespace

Result<GridTemplate> parse_grid_bound_template(std::string_view declarations,
                                               std::string_view bindings, GridCssContext context) {
  try {
    const auto numbers = numeric_bindings(bindings);
    const auto tokens = tokenize(declarations);
    Cursor in(tokens, declarations.size());
    std::size_t start = 0, budget = 1024 * 1024;
    std::string expanded;
    while (!in.empty()) {
      const auto& token = in.next();
      if (token.kind != Kind::function || !equal(token.text, "var")) continue;
      if (!in.at(Kind::ident)) in.fail("expected a custom property reference");
      const auto it = numbers.find(in.next().text);
      if (it == numbers.end()) in.fail("unbound variable");
      if (it->second.size() + 2 > budget) in.fail("variable expansion limit exceeded");
      budget -= it->second.size() + 2;
      expanded.append(declarations.substr(start, token.offset - start));
      // Token boundaries must survive substitution. In particular a
      // number followed by a unit outside var() is not a dimension.
      expanded.append(" ").append(it->second).append(" ");
      if (in.empty()) in.fail("unclosed var()");
      start = in.peek().offset;
      in.expect(')');
      if (start < declarations.size()) ++start; // EOF closers have no source byte.
    }
    expanded.append(declarations.substr(start));
    return parse_grid_template(expanded, context);
  } catch (const Failure& e) {
    return std::unexpected(Error{ErrorCode::invalid_argument,
        "Grid CSS variable byte " + std::to_string(e.offset) + ": " + e.message});
  }
}

} // namespace cgpui
