#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(std::string_view actual, std::string_view expected) {
  if (actual != expected)
    throw std::runtime_error("expected " + std::string(expected) + ", got " + std::string(actual));
}

void computed_lists() {
  // Grid §7.2.5 retains computed repeat notation. Only the used longhand
  // (§7.2.6.2) substitutes one set per inherited line.
  for (const std::string axis : {"rows", "columns"}) {
    const auto property = "grid-template-" + axis;
    const std::string value = "subgrid [s] repeat(2, [a] []) repeat(auto-fill, [b]) repeat(1, [c]) [e]";
    const auto css = property + ":" + value;
    const auto g = parse_grid_template(css).value();
    check(grid_css_value(css, property, {}, true).value(), value);
    check(grid_css_value(serialize_grid_css(g), property).value(), value);
    check(GridLayout{}.resolved_template_css(g).value(), axis == "rows" ? value + " / none" : "none / " + value);
    const auto& list = axis == "rows" ? g.row_repeats : g.column_repeats;
    if (list.size() != 3 || list[0].count != 2 || list[1].mode != GridTrack::Repeat::fill ||
        list[2].count != 1 || list[0].before != 1 || list[2].before != 1)
      throw std::runtime_error("name repeats were flattened before the inherited span was known");
  }
  const auto huge = parse_grid_template("grid-template-columns:subgrid repeat(2147483647, [])").value();
  check(grid_css_value(serialize_grid_css(huge), "grid-template-columns").value(), "subgrid repeat(2147483647, [])");
}

void used_lists() {
  const auto parent = parse_grid_template("grid:10px / repeat(6, [outer] 10px)").value();
  const auto used = [&](std::string list, std::string_view expected, bool assigned = true) {
    auto nested = grid().grid_template(parse_grid_template("grid-template-columns:subgrid " + list).value());
    if (assigned) nested = std::move(nested).col_span_full();
    auto root = grid().grid_template(parent).child(std::move(nested)).build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    check(frame.subgrids.at(0).columns.resolved_css(), expected);
  };
  used("repeat(2,[a]) repeat(auto-fill,[x]) repeat(2,[b])", "subgrid [a] [a] [x] [x] [x] [b] [b]");
  used("[s] repeat(auto-fill,[x] [y]) repeat(2,[a]) [e]", "subgrid [s] [x] [y] [a] [a] [e] []");
  used("repeat(auto-fill,[x]) repeat(2147483647,[b])", "subgrid [b] [b] [b] [b] [b] [b] [b]");
  used("repeat(auto-fill,[x])", "subgrid [x] [x]", false);
  used("repeat(2, [a] []) repeat(1,[e])", "subgrid [a] [] [a] [] [e]", false);
}

void typed_suffix() {
  auto sub = GridTemplate::css();
  sub.subgrid_columns = true;
  sub.column_repeats = {
      {.before=0, .names={{"a"}}, .mode=GridTrack::Repeat::fill},
      {.before=0, .names={{"b"}}, .count=2}};
  auto root = grid().grid_cols(4).size(80,20)
      .child(grid().grid_template(sub).col_span_full().child(div().col_start("b"))).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  check(frame.subgrids.at(0).columns.resolved_css(), "subgrid [a] [a] [a] [b] [b]");
  grid_test::expect(grid_test::grid_node(root).children().front(), 0, {{60,0},{20,20}});
}

void typed_boundaries() {
  auto sub = parse_grid_template("grid-template-columns:subgrid").value();
  sub.column_repeats = {
      {.before=1, .names={{"outside"}}}, // No base list: only insertion index 0 is valid.
      {.names={{"a","a"}}, .count=2, .before_names={"s"}, .after_names={"b"}},
      {.names={{"c"}}, .mode=GridTrack::Repeat::fill, .before_names={"b"}, .after_names={"z"}}};
  const auto css = serialize_grid_css(sub);
  check(grid_css_value(css, "grid-template-columns", {}, true).value(),
        "subgrid [s] repeat(2, [a a]) [b] [b] repeat(auto-fill, [c]) [z]");
  const auto parent = parse_grid_template("grid:20px / repeat(7, [a] 10px)").value();
  for (const auto& t : {sub, parse_grid_template(css).value()}) {
    auto root = grid().grid_template(parent)
        .child(grid().grid_template(t).child(div().col_start("b", 2)))
        .child(grid().grid_template(t).col_span_full()).build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    check(frame.subgrids.at(0).columns.resolved_css(), "subgrid [s] [a a] [a a] [b] [b] [z]");
    check(frame.subgrids.at(1).columns.resolved_css(), "subgrid [s] [a a] [a a] [b] [b] [c] [c] [z]");
    grid_test::expect(grid_test::grid_node(root).children().front(), 0, {{40,0},{10,20}});
  }
}
} // namespace

int main() {
  try {
    typed_suffix();
    typed_boundaries();
    computed_lists();
    used_lists();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
