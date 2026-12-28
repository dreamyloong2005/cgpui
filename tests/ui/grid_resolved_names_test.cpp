#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void equal_css(const std::string& actual, std::string_view expected) {
  if (actual != expected)
    throw std::runtime_error("expected " + std::string(expected) + ", got " + actual);
}

void escaped_names() {
  // The last character of an escaped identifier is not a reliable
  // indication that a bracketed set has just begun.
  const std::string list = R"([edge\[ second \[ \] \31 st -\32 nd \- \7f  end] 4px [tail])";
  const auto css = "grid-template-columns:" + list;
  const auto t = parse_grid_template(css).value();
  const auto used = GridElement(t).layout_grid({}).columns;
  equal_css(used.resolved_css(), list);
  equal_css(grid_css_value(serialize_grid_css(t), "grid-template-columns").value(), list);
  if (parse_grid_template("grid-template-columns:" + used.resolved_css()).value().column_names != used.names)
    throw std::runtime_error("escaped line identifiers did not reparse as separate names");

  const std::string nul(1, '\0');
  GridUsedTracks typed;
  typed.sizes = {1};
  typed.names = {{nul + "foo", "n" + nul + "m"}, {"-" + nul}};
  const auto expected = "[\uFFFDfoo n\uFFFDm] 1px [-\uFFFD]";
  equal_css(typed.resolved_css(), expected);
  const auto input = "grid-template-columns:[" + nul + "foo n" + nul + "m] 1px [-" + nul + "]";
  equal_css(grid_css_value(input, "grid-template-columns", {}, true).value(), expected);
  equal_css(grid_css_value(R"(grid-template-columns:[\0 foo n\0 m] 1px [-\0 ])",
                           "grid-template-columns").value(), expected);
}

void standalone() {
  const auto t = parse_grid_template(R"(grid-template-columns:[] repeat(auto-fit, [a b] 10px [x\[]) [z];
                                        grid-template-rows:[a] repeat(2, [b] 4px [a]) [c])").value();
  auto box = grid().grid_template(t).size(30,8).child(div().col_start(2)).build();
  const auto layout = grid_test::grid_node(box).layout_grid({});
  equal_css(layout.columns.resolved_css(), R"([a b] 0px [x\[ a b] 10px [x\[ a b] 0px [x\[ z])");
  equal_css(layout.rows.resolved_css(), "[a b] 4px [a b] 4px [a c]");
}

void subgrid() {
  const auto parent = parse_grid_template(
      "grid:10px / [outer] repeat(4,[a] 10px [b]) [c];grid-template-areas:'a a b b'").value();
  const auto check = [&](std::string specified, std::string_view expected) {
    auto style = parse_grid_template("grid-template-columns:subgrid " + specified).value();
    auto grid_box = grid().grid_template(parent)
        .child(grid().grid_template(style).col_span_full()).build();
    const auto frame = grid_test::grid_node(grid_box).layout_grid({});
    equal_css(frame.subgrids.at(0).columns.resolved_css(), expected);
  };
  // The four examples from Grid 2 §7.2.6.2, with identically named
  // parent lines and generated area names excluded from the result.
  check("[a] repeat(auto-fill, [b]) [c]", "subgrid [a] [b] [b] [b] [c]");
  check("[a] [a] [a] [a] repeat(auto-fill, [b]) [c] [c]", "subgrid [a] [a] [a] [a] [c]");
  check("[] [a]", "subgrid [] [a] [] [] []");
  check("[a] [b] [c] [d] [e] [f]", "subgrid [a] [b] [c] [d] [e]");
  check(R"(repeat(auto-fill, [x\[ next] []) [a-start])", R"(subgrid [x\[ next] [] [x\[ next] [] [a-start])");
}
} // namespace

int main() {
  try {
    escaped_names();
    standalone();
    subgrid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
