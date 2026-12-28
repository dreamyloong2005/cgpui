#include "flex_css_internal.hpp"
#include "grid_calculation_internal.hpp"

#include <algorithm>

namespace cgpui::flex_css {
namespace {

using K = FlexBasisKind;

bool function(const Cursor& in) {
  if (!in.at(Kind::function)) return false;
  const auto& word = in.peek().text;
  return grid_css::equal(word, "fit-content") || grid_css::equal(word, "stretch");
}

constexpr std::pair<std::string_view, K> keywords[] = {
    {"auto", K::automatic}, {"content", K::content}, {"max-content", K::max_content},
    {"min-content", K::min_content}, {"fit-content", K::fit_content}, {"stretch", K::stretch}};

} // namespace

std::string length_text(Cursor& in, bool computed) {
  auto source = in;
  const auto track = grid_css::length(in);
  if (computed) {
    // A folded zero length contributes nothing to a Flex percentage.
    // Keep 0% in mixed lengths: its basis may still be indefinite.
    if (track.calculation) {
      const auto terms = grid_detail::Formula::terms(track.calculation);
      if (terms.size() == 1 && terms[0].op == grid_detail::MathOp::length &&
          terms[0].percentage && terms[0].pixels == 0)
        return grid_css::size_text(GridTrack::percent(std::max(0.f, terms[0].percent)));
    }
    return grid_css::size_text(track);
  }
  if (source.at(Kind::function)) return expression_text(source);
  return grid_css::value_size(source, false);
}

std::string basis_text(Cursor& in, bool computed) {
  for (auto [word, kind] : keywords)
    if (in.take(word)) return std::string(word);
  if (function(in)) {
    auto name = lower(in.next().text);
    auto argument = length_text(in, computed);
    in.expect(')');
    return name + "(" + argument + ")";
  }
  return length_text(in, computed);
}

FlexBasis read_basis(std::string_view text) {
  for (auto [word, kind] : keywords)
    if (text == word) return {.kind = kind};
  const auto tokens = grid_css::tokenize(text);
  Cursor in(tokens, text.size());
  FlexBasis result{.kind = K::length};
  if (function(in)) {
    result.kind = in.next().text == "stretch" ? K::stretch : K::fit_content;
    result.function = true;
  }
  const auto t = grid_css::length(in);
  result.calculation = t.calculation;
  result.percentage = t.kind == GridTrack::Kind::percentage;
  result.pixels = result.percentage ? t.offset : t.value;
  result.percent = result.percentage ? t.value : 0;
  if (result.function) in.expect(')');
  in.finish();
  return result;
}

} // namespace cgpui::flex_css
