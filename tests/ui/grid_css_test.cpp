#include "cgpui/ui/grid_css.hpp"
#include "grid_test_support.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;

template <class T>
T parsed(Result<T> result) {
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void areas() {
  auto css = parsed(parse_grid_template(R"(
    display: grid;
    grid-template: [top] "bar bar" 20px [base] [cut] "menu main" 1fr / 30px 1fr;
    gap: 4px 8px;
  )"));
  if (css.row_names.at(1) != std::vector<std::string>{"base", "cut"})
    throw std::runtime_error("area row line names were not combined");
  auto item = [](const char* s) { return div().grid_placement(parsed(parse_grid_placement(s))); };
  auto root = grid().grid_template(std::move(css)).size(100, 70)
      .child(item("grid-area: bar")).child(item("grid-area: main"))
      .child(item("grid-area: 2 / 1 / -1 / span 1")).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {100, 20}});
  grid_test::expect(root, 1, {{38, 24}, {62, 46}});
  grid_test::expect(root, 2, {{0, 24}, {30, 46}});
}

void overrides() {
  auto multicol = parsed(parse_grid_template("column-count:2;column-gap:17px;grid:auto / 12px"));
  if (multicol.columns.size() != 1 || multicol.column_gap != 17 ||
      !parse_grid_template("column-count:auto") || parse_grid_template("column-count:0") ||
      parse_grid_template("column-count:1.5") || parse_grid_template("column-count:auto 2"))
    throw std::runtime_error("multicol count must not create tracks or reset column-gap");
  if (parsed(parse_grid_placement("order:-17014118346")).order != std::numeric_limits<int>::min() ||
      parsed(parse_grid_placement("order:+17014118346")).order != std::numeric_limits<int>::max() ||
      parsed(parse_grid_placement("order:2147483646")).order != 2147483646 ||
      parse_grid_placement("order:2147483648.5"))
    throw std::runtime_error("order must saturate only large integers");
  auto old = parsed(parse_grid_template("grid:repeat(3,10px) / repeat(4,20px)"));
  auto replaced = div().grid_template(old).grid_cols(2).grid_rows(1).size(150, 50).build();
  const auto layout = grid_test::grid_node(replaced).layout_grid({});
  if (layout.columns.sizes.size() != 2 || layout.rows.sizes.size() != 1)
    throw std::runtime_error("builder did not replace repeat groups");
  auto last = div().col_end(4).col_span(2).build();
  const auto roundtrip = parsed(parse_grid_placement(serialize_grid_css(last->grid_placement())));
  if (roundtrip.column.end != 4 || roundtrip.column.span != 2)
    throw std::runtime_error("end-anchored span round trip");
  auto grid = parsed(parse_grid_template(
      "grid-auto-flow: column; grid-auto-columns: 3fr; GAP: 5px !important; "
      "grid: dense auto-flow 20px 30% / 1fr 2fr; grid-row-gap: 11px; "
      "GRID-template: none / repeat(2, 10px);"));
  if (grid.flow != GridAutoFlow::row_dense || !grid.auto_columns.empty() ||
      grid.auto_rows.size() != 2 || grid.row_gap != 5 || grid.column_repeats.size() != 1)
    throw std::runtime_error("shorthand reset or declaration ordering");
  auto item = parsed(parse_grid_placement(
      "grid-area: foo; grid-column: span a / span b; grid-column-start: 2; "
      "grid-row-end: -1; order: -3; break-inside: avoid; margin: 0 auto;"));
  if (item.column.start != 2 || item.column.span_name != "b" || item.column.span_start ||
      item.row.start_name != "foo" || item.row.end != -1 || item.order != -3 ||
      !item.breaks.avoid_inside || !item.auto_margins.left || item.auto_margins.top)
    throw std::runtime_error("specified grid line precedence");
}

void intrinsic() {
  using S = GridInlineSizing;
  const auto check = [](std::string_view source, S expected) {
    auto grid = parsed(parse_grid_template(source));
    if (grid.inline_sizing != expected ||
        parsed(parse_grid_template(serialize_grid_css(grid))).inline_sizing != expected)
      throw std::runtime_error("intrinsic sizing precedence or serialization");
  };
  check("inline-size: min-content; display: grid", S::min_content);
  check("display: inline-grid; inline-size: max-content", S::max_content);
  check("inline-size: fit-content; display: inline grid", S::fit_content);
  check("display: inline-grid; inline-size: fit-content; inline-size: auto", S::inline_grid);
  check("display: inline-grid; display: grid block; inline-size: initial", S::automatic);
  check("inline-size: max-content !important; inline-size: initial", S::max_content);
  auto both = parsed(parse_grid_template(
      "inline-size:max-content;block-size:min-content !important;block-size:initial"));
  auto copy = parsed(parse_grid_template(serialize_grid_css(both)));
  if (copy.inline_sizing != S::max_content || copy.block_sizing != GridSizing::min_content)
    throw std::runtime_error("independent logical size declarations");
}

void resets() {
  auto g = parsed(parse_grid_template(
      "grid: auto-flow dense 23px / 20px; gap: 2px 4px; direction: rtl; "
      "grid-template: unset; row-gap: INITIAL; direction: initial;"));
  if (!g.columns.empty() || g.auto_rows.size() != 1 || g.flow != GridAutoFlow::row_dense ||
      g.column_gap != 4 || g.row_gap || g.rtl) throw std::runtime_error("template reset");
  auto p = parsed(parse_grid_placement(
      "grid-area: body; grid-row: unset; grid-column-end: INITIAL; order: 6; "
      "order: unset; margin: auto; margin-right: initial;"));
  if (!p.row.start_name.empty() || p.column.start_name != "body" || !p.column.end_name.empty() ||
      p.order || p.auto_margins.right || !p.auto_margins.left)
    throw std::runtime_error("item reset");
}

void round_trip() {
  for (const char* source : {
      R"(grid: [x] "a a" 30% "b c" / [\31 st] 4pc 1fr [z]; place-items: end first baseline)",
      "grid-template-columns: [a] repeat(2, [b] 10px 20% [d]) [e] "
      "repeat(auto-fill, minmax(15px, 2fr)) [f] 30px [g]",
      "grid: subgrid [a] repeat(2, [b] []) repeat(auto-fill, [x]) [z] / auto-flow dense 1fr",
      "display: inline-grid; grid: none; writing-mode: vertical-rl; direction: rtl;"
      "grid-auto-columns: fit-content(56%) max-content 1.3e2px; place-content: safe end center",
      "grid-template-rows: minmax(calc(25% - 1em), calc(50% + 3px)); gap: calc(10% + 4px)"}) {
    auto first = serialize_grid_css(parsed(parse_grid_template(source)));
    if (serialize_grid_css(parsed(parse_grid_template(first))) != first)
      throw std::runtime_error("unstable template: " + first);
  }
  auto item = parsed(parse_grid_placement(
      R"(grid-area: \31 st / i 2 sPaN / -2 / end; place-self: last baseline safe center)"));
  if (item.row.start_name != "1st" || !item.column.span_start || item.column.span != 2)
    throw std::runtime_error("escaping or span ordering");
  const auto text = serialize_grid_css(item);
  if (serialize_grid_css(parsed(parse_grid_placement(text))) != text)
    throw std::runtime_error("unstable placement: " + text);
}

void invalid() {
  if (parse_grid_template("grid-template-rows: subgrid repeat(1000000, [" +
                          std::string(5000, 'x') + "])"))
    throw std::runtime_error("unbounded name expansion");
  if (parse_grid_template("grid-auto-columns: 1em", {.em = -2}) ||
      parse_grid_template("grid-auto-rows: 0vh", {.viewport_height = std::numeric_limits<float>::infinity()}))
    throw std::runtime_error("invalid length context accepted");
  for (auto bad : {"grid: 1fr", "grid: 'a b' / repeat(2, 20px)", "grid: 'a a' 'a b'",
                   "grid-template-columns: subgrid repeat(auto-fill, [a]) repeat(auto-fill, [b])",
                   "grid-template-rows: subgrid repeat(auto-fit, [a])",
                   "grid-template-rows: repeat(-3, 1px)", "grid-auto-rows: 1e99px",
                   "inline-size: 45fr", "block-size: inline-grid", "row-gap: initial 1px",
                   "grid: unset / auto",
                   "grid-auto-columns: calc(10px+ 4px)",
                   "grid-template-rows: repeat(auto-fit, 1fr)", "grid: [span] 1fr / auto",
                   "grid-auto-flow: dense dense", "grid-template-columns: subgrid 10px",
                   "grid-auto-rows: minmax(1fr, auto)", "grid: none; gap: /*",
                   "grid-template-rows: repeat(auto-fill, 1px) repeat(auto-fit, 2px)"}) {
    auto result = parse_grid_template(bad);
    if (result || result.error().code != ErrorCode::invalid_argument)
      throw std::runtime_error(bad);
  }
  for (auto bad : {"grid-row: span", "grid-row: 0", "grid-column: 1.0",
                   "grid-area: a / b / c / d / e", "grid-row: a span 2",
                   "grid-column-end: span -1 a", "grid-column: auto 1", "grid-row: 3 /"})
    if (parse_grid_placement(bad)) throw std::runtime_error(bad);
}
} // namespace

int main() {
  try {
    areas();
    overrides();
    intrinsic();
    resets();
    round_trip();
    invalid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
