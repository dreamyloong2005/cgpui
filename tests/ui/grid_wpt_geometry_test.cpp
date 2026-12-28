// Native geometry adaptations, not a browser WPT harness. Source root:
// https://github.com/web-platform-tests/wpt/tree/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/
// Ahem runs without break opportunities are represented by fixed boxes.
#include "grid_test_support.hpp"

#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using grid_test::expect;
using grid_test::grid_node;

ElementBuilder css(std::string_view declaration) {
  auto t = parse_grid_template(declaration);
  if (!t) throw std::runtime_error(std::string(declaration) + ": " + t.error().message);
  return div().grid_template(std::move(*t));
}

void check(const GridUsedTracks& tracks, std::string_view expected) {
  const auto actual = tracks.resolved_css();
  if (actual != expected)
    throw std::runtime_error("expected " + std::string(expected) + ", got " + actual);
}

// layout-algorithm/grid-find-fr-size-restart-algorithm.html
void freeze_zero_fr() {
  auto g = css("grid: 1fr / repeat(2, 0fr 1fr)").size(100, 100)
      .child(div()).child(div().w(30)).child(div().w(50)).child(div()).build();
  check(grid_node(g).layout_grid({}).columns, "0px 30px 50px 20px");
  expect(g, 3, {{80, 0}, {20, 100}});
}

// layout-algorithm/grid-flex-track-intrinsic-sizes-002.html
void flex_group_order() {
  const auto run = [](std::string_view tracks, std::string_view expected, bool small = false) {
    auto g = css("grid-template: " + std::string(tracks) + " / " + std::string(tracks))
        .size(50, 50)
        .grid_areas(small ? std::vector<std::string>{"a . .", ". . .", ". . b"}
                          : std::vector<std::string>{". . . .", ". a . .", ". . . .", ". . . b"})
        .child(div().col_start(1).col_end("a").row_start(1).row_end("a").size(60, 60))
        .child(div().col_start("a").col_end("b").row_start("a").row_end("b").size(150, 150))
        .build();
    const auto result = grid_node(g).layout_grid({});
    check(result.columns, expected);
    check(result.rows, expected);
  };
  run("1fr auto auto auto", "10px 50px 50px 50px");
  run("minmax(0, 1fr) auto auto auto", "0px 50px 50px 50px");
  run("1fr 1fr 1fr 1fr", "30px 50px 50px 50px");
  run("1fr 1fr 1fr 4fr", "30px 30px 25px 100px");
  run("1fr 1fr 1fr", "60px 50px 50px", true);
}

// layout-algorithm/grid-spanning-items-unspanned-track-growth-limit-001.html
void unspanned_limits() {
  auto cols = css("grid-template-columns: auto auto auto auto").w(350)
      .child(div().col_start(1).col_end(3).row_start(1).size(100, 10))
      .child(div().col_start(2).col_end(5).row_start(2).size(300, 10)).build();
  check(grid_node(cols).layout_grid({}).columns, "50px 50px 125px 125px");
  auto rows = css("grid: auto auto auto auto / 10px 10px").w(100)
      .child(div().row_start(1).row_end(3).col_start(1).size(10, 100))
      .child(div().row_start(2).row_end(5).col_start(2).size(10, 300)).build();
  check(grid_node(rows).layout_grid({}).rows, "50px 50px 125px 125px");
}

// layout-algorithm/minmax-tracks-with-fixed-breadths.html
// layout-algorithm/automatic-minimum-size-clamped-to-fixed-max-track-sizing-function.html
void fixed_breadths() {
  const auto run = [](std::string track, float height, float content, std::string_view expected) {
    auto box = css("grid-template-columns: 50px; grid-auto-rows: minmax(" + track + ")");
    if (height > 0) box = std::move(box).h(height);
    auto g = std::move(box).child(div().child(div().h(content))).build();
    check(grid_node(g).layout_grid({}).rows, expected);
  };
  for (const std::string min : {"auto", "min-content", "max-content"}) {
    run(min + ", 40px", 300, 10, "40px");
    run(min + ", 20%", 300, 10, "60px");
    run(min + ", calc(10% + 10px)", 300, 10, "40px");
  }
  for (const std::string max : {"min-content", "max-content"}) {
    run("30px, " + max, 300, 10, "30px");
    run("10%, " + max, 300, 10, "30px");
    run("calc(5% + 15px), " + max, 300, 10, "30px");
  }
  run("30px, auto", 20, 10, "30px");
  run("150%, auto", 20, 10, "30px");
  run("calc(50% + 20px), auto", 20, 10, "30px");
  run("20px, 40px", 300, 10, "40px");
  run("auto, 40px", 0, 10, "40px");
  run("30px, auto", 0, 10, "30px");
  run("auto, 40px", 0, 100, "40px");
  run("auto, 40px", 300, 100, "40px");
  run("auto, 40px", 300, 20, "40px");
  run("auto, max-content", 0, 100, "100px");
  run("auto, 20%", 300, 100, "60px");
  run("auto, calc(10% + 10px)", 300, 100, "40px");
  constexpr auto base = "grid-template-columns: 50px; grid-auto-rows: minmax(auto, 40px)";
  auto specified = css(base).child(div().min_h(100).child(div().h(100))).build();
  check(grid_node(specified).layout_grid({}).rows, "100px");
  auto hidden = css(base).child(div().overflow_hidden().child(div().h(100))).build();
  check(grid_node(hidden).layout_grid({}).rows, "40px");
  auto span = css(base).row_gap(10).child(div().row_span(2).child(div().h(200))).build();
  check(grid_node(span).layout_grid({}).rows, "40px 40px");
  expect(span, 0, {{0, 0}, {50, 90}});
}

// layout-algorithm/grid-percent-cols-spanned-shrinkwrap-001.html
// layout-algorithm/grid-fit-content-indefinite-percentage-not-stretched-001.html
void cyclic_percentages() {
  auto g = css("display: inline-grid; grid-template-columns: auto 20% auto")
      .child(div().child(div().size(20, 20)))
      .child(div().col_start(3).child(div().size(20, 20)))
      .child(div().col_span(3).child(div().size(100, 20))).build();
  check(grid_node(g).layout_grid({}).columns, "40px 20px 40px");
  expect(g, 2, {{0, 20}, {100, 20}});
  auto fit = css("grid-template-columns: 100px; grid-auto-rows: fit-content(50%)")
      .min_h(200).child(div().child(div().h(100))).build();
  check(grid_node(fit).layout_grid({}).rows, "100px");
}

// layout-algorithm/grid-find-fr-size-gutters-001.html
// layout-algorithm/grid-find-fr-size-gutters-002.html
void flex_gutters() {
  auto fixed = css("grid: 50px 1fr / 100px 1fr; grid-gap: 10px 20px").size(200, 100)
      .child(div().col_span(2)).child(div()).child(div()).build();
  (void)fixed->layout({});
  expect(fixed, 0, {{0, 0}, {200, 50}});
  expect(fixed, 1, {{0, 60}, {100, 40}});
  expect(fixed, 2, {{120, 60}, {80, 40}});
  for (const bool zero : {false, true}) {
    for (const int columns : {1, 2}) {
      for (const int rows : {1, 2}) {
        if (rows == 1 && columns == 1) continue;
        auto g = css(zero ? "display:inline-grid;grid:0px 1fr / 0px 1fr"
                          : "display:inline-grid;grid:50px 1fr / 100px 1fr")
            .row_gap(50).column_gap(100)
            .child(div().col_span(columns).row_span(rows).child(div().size(10, 10))).build();
        (void)g->layout({});
        expect(g, 0, {{0, 0}, {100.0F * (columns - zero), 50.0F * (rows - zero)}});
      }
    }
  }
}

// placement/grid-implicit-columns-for-items-locked-to-row-001.html
void row_locked() {
  auto two = css("grid: 40px 40px / repeat(3, 50px); grid-auto-columns: 30px")
      .child(div().row_start(1)).child(div().row_start(1))
      .child(div().row_start(1)).child(div().row_start(1))
      .child(div().row_start(2)).child(div().row_start(2))
      .child(div().row_start(2)).child(div().row_start(2)).build();
  check(grid_node(two).layout_grid({}).columns, "50px 50px 50px 30px");
  for (int i = 0; i < 8; ++i)
    expect(two, i, {{50.0F * (i % 4), 40.0F * (i / 4)}, {i % 4 == 3 ? 30.0F : 50.0F, 40}});
  auto cycle = css("grid:40px / repeat(3,50px); grid-auto-columns:30px 10px")
      .child(div().row_start(1)).child(div().row_start(1)).child(div().row_start(1))
      .child(div().row_start(1)).child(div().row_start(1)).build();
  check(grid_node(cycle).layout_grid({}).columns, "50px 50px 50px 30px 10px");
  expect(cycle, 4, {{180, 0}, {10, 40}});
}

// placement/grid-placement-unknown-named-grid-line-001.html
void span_from_implicit() {
  auto root = css("grid-template-columns:50px [middle] 100px;grid-auto-columns:10px;"
                  "grid-template-rows:30px [middle] 60px;grid-auto-rows:5px")
      .child(div().grid_placement(parse_grid_placement("grid-column:span middle / 6;"
                                                      "grid-row:span middle / 6").value()))
      .child(div().grid_placement(parse_grid_placement("grid-column:-6 / span middle;"
                                                      "grid-row:-6 / span middle").value())).build();
  (void)root->layout({});
  expect(root, 0, {{80, 45}, {130, 75}});
  expect(root, 1, {{0, 0}, {80, 45}});
}

// grid-items/grid-items-percentage-{paddings,margins}-*.html
void percentage_edges() {
  auto placement = parse_grid_placement("margin-left:10%;padding:calc(5% + 2px) 0");
  if (!placement || parse_grid_placement("padding-left:-5%") ||
      !parse_grid_placement(serialize_grid_css(*placement)) ||
      grid_css_value("padding:1em 2% 1em 2%", "padding").value() != "1em 2%")
    throw std::runtime_error("grid item edge declarations");
  auto root = css("grid-template-columns:1fr;justify-items:start")
      .child(div().grid_placement(*placement).size(15, 10)).build();
  for (float width : {100, 200, 100}) {
    auto state = grid_node(root).layout_grid({.constraints = {.max_size = {width, 100}}});
    const auto& node = dynamic_cast<const StyledElement&>(*grid_node(root).children().front());
    if (node.style().margin.left != width / 10 || node.style().padding.top != width / 20 + 2 ||
        node.style_state().base.padding.top != 0 || state.box.size.height != 14 + width / 10)
      throw std::runtime_error("grid percentage edges must use current area inline size");
  }
}

// grid-definition/grid-auto-explicit-rows-001.html
void area_auto_pattern() {
  auto root = css(R"(grid-template-areas:"a b c" "d e f" "g e h";
      grid-template-rows:11px 13px; grid-auto-rows:17px 19px;
      grid-template-columns:23px 29px; grid-auto-columns:31px 37px)")
      .child(div().col_start(1).col_end(5).row_start(1).row_end(5)).build();
  (void)root->layout({});
  expect(root, 0, {{0, 0}, {120, 60}});
}

// placement/grid-placement-using-named-grid-lines-003.html
// placement/grid-placement-using-named-grid-lines-006.html
void auto_repeat_named() {
  auto explicit_line = css("grid-template-columns:repeat(auto-fill,100px 100px) "
      "[area-start] 100px [area-end]; grid-template-rows:repeat(auto-fill,100px "
      "100px [area-start]) [area-start] 100px [area-end]")
      .size(300, 300).child(div().grid_area("area")).build();
  (void)explicit_line->layout({});
  expect(explicit_line, 0, {{200, 200}, {100, 100}});
  auto implicit_line = css(R"(grid-template-areas: ". ." ". foo";
      grid-template-columns: repeat(auto-fill, 100px) [foo-start];
      grid-template-rows: repeat(auto-fill, 100px) [foo-start])")
      .size(300, 300).child(div().col_start("foo-start", 1).row_start("foo-start", 1)).build();
  (void)implicit_line->layout({});
  expect(implicit_line, 0, {{100, 100}, {100, 100}});
}

} // namespace

int main() {
  try {
    freeze_zero_fr();
    flex_group_order();
    unspanned_limits();
    fixed_breadths();
    cyclic_percentages();
    flex_gutters();
    row_locked();
    area_auto_pattern();
    span_from_implicit();
    percentage_edges();
    auto_repeat_named();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
