#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void canonical_rows() {
  // §7.3.1 applies to specified as well as computed values, including
  // serialization of a native typed template that did not come from CSS.
  const auto css = R"(grid-template: "  1st...名-2  " 10px "\9 x \a ..  y " 12px / 10px 20px 30px)";
  const auto canonical = R"("1st . 名-2" 10px "x . y" 12px / 10px 20px 30px)";
  const auto parsed = parse_grid_template(css).value();
  auto typed = parsed;
  typed.areas = {"   1st....名-2 ", "\t x\n..y\t"};
  for (const auto& g : {parsed,typed}) {
    const auto serialized = serialize_grid_css(g);
    if (serialized.find(R"(grid-template-areas: "1st . 名-2" "x . y";)") == std::string::npos)
      throw std::runtime_error("noncanonical typed area strings: " + serialized);
    if (grid_css_value(serialized, "grid-template-areas").value() != R"("1st . 名-2" "x . y")" ||
        GridLayout{}.resolved_template_css(g).value() != canonical)
      throw std::runtime_error("inconsistent area tokens across styles and layout snapshots");
  }
  for (const bool computed : {false, true})
    if (grid_css_value(css, "grid-template", {}, computed).value() != canonical)
      throw std::runtime_error("shorthand did not canonicalize area strings");
  auto root = grid().grid_template(typed).child(div().grid_placement(
      parse_grid_placement(R"(grid-area:\31 st)").value())).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0,0},{10,10}});
}

void whitespace() {
  // CSS Syntax §4.2 whitespace is LF, TAB and SPACE. Escape consumption
  // happens after preprocessing: an escaped CR or FF is not an LF.
  for (auto invalid : {"a\vb", "a\rb", "a\fb", "a/b", "a!b", "a;b"}) {
    auto typed = GridTemplate::css();
    typed.areas = {invalid};
    if (valid_grid_areas(typed.areas) || parse_grid_template(serialize_grid_css(typed)))
      throw std::runtime_error("trash token accepted in a typed template");
  }
  for (auto row : {R"(a\b b)", R"(a\c b)", R"(a\d b)", "a\vb", "  "}) {
    const auto css = "grid-template-areas:'" + std::string(row) + "'";
    if (parse_grid_template(css) || grid_css_text(css)) throw std::runtime_error("invalid area: " + css);
  }
  const auto nbsp = "grid-template-areas:'a\u00A0b'";
  if (grid_css_value(nbsp, "grid-template-areas").value() != "\"a\u00A0b\"")
    throw std::runtime_error("a non-ASCII identifier was split by locale-sensitive whitespace");
}

void string_end() {
  // CSS Syntax §4.3.5 returns a string-token, not a bad-string-token,
  // at EOF. A trailing backslash is ignored only within that string.
  for (const std::string prop : {"grid-template-areas", "grid-template", "grid"}) {
    const auto css = prop + R"(: "a...b" '\31 st..c\)";
    const auto expected = R"("a . b" "1st . c")";
    const auto parsed = parse_grid_template(css);
    if (!parsed || grid_css_value(css, prop).value() != expected ||
        grid_css_value(css, prop, {}, true).value() != expected ||
        grid_css_text(css).value() != prop + ": " + expected + ";" ||
        grid_css_value(prop + ":'a...b", prop).value() != R"("a . b")")
      throw std::runtime_error("end-of-input string recovery: " + css);
    for (auto bad : {"'a\nb", "'a\rb", "'a\fb", "'a b' 'c", "'a a' 'a b", "'a/b", "'\\"}) {
      if (parse_grid_template(prop + ":" + bad) || grid_css_text(prop + ":" + bad))
        throw std::runtime_error("invalid area at end of input: " + prop + ":" + bad);
    }
  }
}
} // namespace

int main() {
  try {
    canonical_rows();
    whitespace();
    string_end();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
