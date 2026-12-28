#include "grid_test_support.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;

void two_tracks() {
  auto root = div().css_grid().grid_cols({GridTrack::auto_size(), GridTrack::auto_size()})
      .child(div().css_grid().subgrid_cols().col_span_full().column_gap(100)
          .child(div().css_grid().subgrid_cols().col_span_full().column_gap(0)
              .child(div().size(10, 10)).child(div().size(10, 10)))).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  if (frame.columns.sizes != std::vector<float>{10, 10})
    throw std::runtime_error("Expected 10px 10px, got " + frame.columns.resolved_css());
}

void grouped_candidates() {
  // Automatic wrappers of equal span must be compared after their
  // own gutters. 4 + 20 beats 10 + 0 regardless of insertion order.
  const auto lanes = parse_grid_template("display:grid-lanes;grid-template-columns:subgrid;column-gap:100px",
                                         {.profile=GridCssProfile::lanes}).value();
  const auto pair = [](bool wide) {
    return div().css_grid().subgrid_cols().col_span(2).column_gap(wide ? 40 : 0)
        .child(div().size(wide ? 4 : 10, 10)).child(div().size(wide ? 3 : 10, 10));
  };
  for (bool first : {false, true}) {
    auto root = div().css_grid().grid_cols({GridTrack::max_content(), GridTrack::max_content()})
        .child(grid().grid_template(lanes).col_span_full().child(pair(first)).child(pair(!first))).build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    if (frame.columns.sizes != std::vector<float>{24, 23})
      throw std::runtime_error("Grouped subgrid insets: " + frame.columns.resolved_css());
  }
}

// An extra candidate cannot reduce the automatic minimum. With a
// fixed empty edge the padding must be carried by a hypothetical span.
void grouped_minima(bool lanes, bool extra) {
  const auto css = lanes ? "display:grid-lanes;grid-template-columns:subgrid" : "grid-template-columns:subgrid";
  auto sub = grid().grid_template(parse_grid_template(css, {.profile=GridCssProfile::lanes}).value())
      .col_span_full().pl(20);
  const auto item = [] { return div().child(div().size(10, 10)); };
  sub = std::move(sub).child(lanes ? item() : item().col_start(2));
  if (extra) sub = std::move(sub).child(lanes ? item() : div().size(1, 10).col_start(2));
  auto root = div().css_grid().w(1).grid_cols({lanes ? GridTrack::auto_size() : GridTrack::px(0),
                                               GridTrack::auto_size()}).child(std::move(sub)).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  if (frame.columns.sizes != std::vector<float>{lanes ? 30.f : 0.f, 30.f})
    throw std::runtime_error(std::string(css) + " extra=" + std::to_string(extra) + ": " + frame.columns.resolved_css());
}

// §9: a track boundary shared through two levels gets both signed
// half-gutters. The middle gap cancels even if larger than a track.
void check(bool rows, int outer, int middle, int inner, int padding, bool reverse) {
  const std::string axis = rows ? "rows" : "columns";
  const auto spec = [&](int gap, bool shared, bool rtl = false) {
    return parse_grid_template("grid-template-" + axis +
        (shared ? ":subgrid" : ":repeat(3,auto)") + ";gap:" + std::to_string(gap) + "px" +
        (rtl ? ";direction:rtl" : "")).value();
  };
  auto sub = [&](int gap, bool rtl) {
    auto builder = grid().grid_template(spec(gap, true, rtl));
    if (rows) return std::move(builder).row_span_full().py(padding);
    return std::move(builder).col_span_full().px(padding);
  };
  auto leaf = sub(inner, false);
  for (float n : {10.f, 20.f, 30.f})
    leaf = std::move(leaf).child(div().size(rows ? 10 : n, rows ? n : 10));
  auto root = grid().grid_template(spec(outer, false))
      .child(sub(middle, reverse).child(std::move(leaf))).build();
  const auto& node = grid_test::grid_node(root);
  const float half = (inner - outer) / 2.f, edge = 2.f * padding;
  const std::vector<float> expected{edge + std::max(0.f, 10 + half),
      std::max(0.f, 20 + 2 * half), edge + std::max(0.f, 30 + half)};
  const auto frame = node.layout_grid({});
  const auto& tracks = rows ? frame.rows : frame.columns;
  if (tracks.sizes != expected)
    throw std::runtime_error(axis + " gaps " + std::to_string(outer) + "/" + std::to_string(middle) +
        "/" + std::to_string(inner) + " padding " + std::to_string(padding) + ": " + tracks.resolved_css());
  const auto& child = grid_test::grid_node(node.children().front()).children().front();
  // A reduced gap can collapse a track. Locate the next line from
  // the owner's track breadth, not from the overflowing child.
  float line = 0;
  for (std::size_t i = 0; i < 3; ++i) {
    const float n = 10.f * (i + 1);
    const float start = i == 0 ? edge : line + half;
    grid_test::expect(child, i, rows ? Rect{{0, start}, {10, n}} : Rect{{start, 0}, {n, 10}});
    line += tracks.sizes[i] + outer;
  }
}
} // namespace

int main() {
  try {
    two_tracks();
    grouped_candidates();
    for (bool lanes : {true, false})
      for (bool extra : {false, true}) grouped_minima(lanes, extra);
    for (bool rows : {false, true})
      for (int padding : {0, 5})
        for (int middle : {0, 10, 30, 100}) {
          check(rows, 0, middle, 0, padding, false);
          check(rows, 20, middle, 0, padding, false);
          check(rows, 20, middle, 30, padding, !rows);
          check(rows, 40, middle, 0, padding, false);
          check(rows, 100, middle, 20, padding, !rows);
          check(rows, 20, middle, 20, padding, !rows);
          check(rows, 0, middle, 100, padding, !rows);
          check(rows, 1, middle, 0, padding, false);
          check(rows, 0, middle, 1, padding, !rows);
        }
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}
