#include "cgpui/markdown/inline.hpp"
#include "../../src/markdown/inline_delimiters_internal.hpp"

#include <initializer_list>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using cgpui::markdown::parse_inline;
using View = std::string_view;
enum Styles { bold = 1, italic = 2, both = 3, strike = 4, code = 8, link = 16, image = 32 };
struct Run { View text; int style; };

bool runs(View s, std::initializer_list<Run> expected) {
  const auto spans = parse_inline(s);
  if (spans.size() != expected.size()) return false;
  auto item = expected.begin();
  std::size_t previous = 0;
  for (const auto& span : spans) {
    const auto flags = bold * span.bold + italic * span.italic + strike * span.strike +
                       code * span.code + link * span.link + image * span.image;
    if (flags != item->style || span.begin < previous || span.end > s.size() || span.begin >= span.end ||
        s.substr(span.begin, span.end - span.begin) != item->text) return false;
    previous = span.end;
    ++item;
  }
  return true;
}
} // namespace

int main() {
  using cgpui::markdown::detail::inline_mates;
  using cgpui::markdown::detail::inline_width;
  const View shared = "***a** b*";
  const auto mates = inline_mates(shared);
  CHECK(mates == std::vector<std::size_t>{8, 5, 4, View::npos, 2, 1, View::npos, View::npos, 0});
  CHECK(inline_width(shared, mates, 0) == 1 && inline_width(shared, mates, 1) == 2);
  CHECK(inline_width(shared, mates, 3) == 0 && inline_width(shared, mates, 4) == 2);
  CHECK(inline_width(shared, mates, 8) == 1 && inline_width(shared, mates, 9) == 0);
  const View literal = R"(\*a\* `_b_` [x](**y**) ![z](~~u~~))";
  const auto hidden = inline_mates(literal);
  for (std::size_t i = 0; i < literal.size(); ++i)
    if (View("*_~").contains(literal[i])) CHECK(hidden[i] == View::npos);
  for (const char ch : {'*', '_'}) {
    const std::string one(1, ch), two(2, ch), three(3, ch);
    CHECK(runs(two + "a " + one + "b" + three, {{"a ", bold}, {"b", both}}));
    CHECK(runs(one + "a " + two + "b" + three, {{"a ", italic}, {"b", both}}));
    CHECK(runs(three + "a" + one + " b" + two, {{"a", both}, {" b", bold}}));
    CHECK(runs(three + "a" + two + " b" + one, {{"a", both}, {" b", italic}}));
    CHECK(runs(three + "a" + one + " b " + one + "c" + three, {{"a", both}, {" b ", bold}, {"c", both}}));
    CHECK(runs(three + "a" + two + " b " + two + "c" + three, {{"a", both}, {" b ", italic}, {"c", both}}));
  }
  CHECK(runs("***中** 👩🏾‍💻* مرحبا", {{"中", both}, {" 👩🏾‍💻", italic}, {" مرحبا", 0}}));
  CHECK(runs("**~~*x*~~** plain", {{"x", both | strike}, {" plain", 0}}));
  CHECK(runs("*a **`*`***", {{"a ", italic}, {"*", both | code}}));
  CHECK(runs("**[a *b***](u) c**", {{"a *b***", bold | link}, {" c", bold}}));
  CHECK(runs("[***a*](u) b**", {{"***a*", link}, {" b**", 0}}));
  CHECK(runs("[***a** b*](x(**))", {{"a", both | link}, {" b", italic | link}}));
  CHECK(runs("![**a *b***](*)", {{"a ", bold | image}, {"b", both | image}}));
  CHECK(runs(R"(***a\* b**)", {{"***a", 0}, {"* b**", 0}}));
  CHECK(runs(R"(***a** `*` b*)", {{"a", both}, {" ", italic}, {"*", italic | code}, {" b", italic}}));
  CHECK(runs("***a** z***", {{"a** z", both}}));
  // An incomplete split must not hide any part of the triple or its tentative mate.
  for (View raw : {"**a***", "*a***", "***a**", "***a*", "***a** tail", "***a* b*",
                   "****a **b****", "a___b__ c_", "~~~x~~ y~", "*a *b***"}) {
    CHECK(runs(raw, {{raw, 0}}));
  }
  constexpr std::size_t depth = 30'000;
  std::string nested, incomplete;
  for (std::size_t i = 0; i < depth; ++i) {
    nested += "***a ";
    incomplete += "***a* ";
  }
  nested += "***x* y**";
  for (std::size_t i = 0; i < depth; ++i) nested += " z***";
  const auto spans = parse_inline(nested);
  CHECK(spans.size() == 2 * depth + 2);
  for (const auto& span : spans) CHECK(span.bold && span.italic);
  CHECK(runs(incomplete, {{incomplete, 0}}));
  return 0;
}
