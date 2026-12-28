#include "grid_test_support.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;

void gutters() {
  const auto root = grid().grid_template(parse_grid_template(
      "grid:30px 30px 10px / 40px;row-gap:9px").value())
      .child(div().row_start(3).grid_breaks({.before=GridBreak::force})).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  for (float height : {30, 34, 39, 60}) {
    auto pages = layout.fragments(height).value();
    if (pages.size() != 3 || pages[0].clip.size.height != 30 || pages[0].remaining != 49 ||
        pages[1].clip.origin.y != 39 || pages[1].clip.size.height != 30 ||
        !pages[1].forced_after || pages[2].clip.origin.y != 78 || pages[2].remaining != 0)
      throw std::runtime_error("gutter survived a row break");
  }
  auto forced = layout.fragments(200).value();
  if (forced.size() != 2 || forced[0].clip.size.height != 69 || !forced[0].forced_after ||
      forced[1].block_offset != 78)
    throw std::runtime_error("forced break did not suppress just the second gutter");
}

void partially_used() {
  GridElement grid(parse_grid_template("grid:repeat(3,40px) / 1fr").value());
  const auto s = grid.layout_grid({});
  auto pages = s.fragments(100, 60).value();
  if (pages.size() != 2 || pages[0].clip.size.height != 40 || pages[1].clip.origin.y != 40 ||
      pages[1].clip.size.height != 80 || pages[0].remaining != 80)
    throw std::runtime_error("first page size leaked into later pages");
  for (float remaining : {0, 35}) {
    auto delayed = s.fragments(100, remaining).value();
    if (delayed.size() != 3 || delayed[0].clip.size.height || delayed[1].clip.size.height != 80)
      throw std::runtime_error("split a fitting row instead of moving it");
  }
  if (s.fragments(100, 101) || s.fragments(100, -1) ||
      s.fragments(100, std::numeric_limits<float>::quiet_NaN()) || s.fragments(0) || s.fragments(-1))
    throw std::runtime_error("unbounded or malformed pagination");
  if (s.fragments(0.0001F).value().size() != 120)
    throw std::runtime_error("fragmentainer progress below one CSS pixel");
}

void context() {
  auto a = parse_grid_placement("grid-area:1/1/3/3;break-after:column;break-inside:avoid-page").value();
  const auto text = serialize_grid_css(a);
  if (text.find("break-after: column;") == std::string::npos ||
      text.find("break-inside: avoid-page;") == std::string::npos ||
      parse_grid_placement("break-inside:left"))
    throw std::runtime_error("lost fragmentation target");
  GridElement grid(parse_grid_template("grid:repeat(3,30px)/repeat(3,20px);direction:rtl").value());
  auto item = div().build();
  item->set_grid_placement(a);
  grid.children().push_back(std::move(item));
  auto s = grid.layout_grid({});
  const auto rows = s.break_points(GridFragmentainer::column);
  const auto pages = s.fragments(100, 40).value();
  auto clips = s.fragments(200, 200, GridFragmentainer::column, true).value();
  if (rows[1] != GridBreak::automatic || rows[2] != GridBreak::force ||
      s.row_breaks[1] != GridBreak::avoid || s.row_breaks[2] != GridBreak::automatic ||
      pages.size() != 2 || pages[0].clip.size.height || pages[1].clip.size.height != 90 ||
      clips.size() != 2 || !clips[0].forced_after || clips[0].clip.origin.x != 20 ||
      clips[0].clip.size.width != 40 || clips[1].clip.origin.x != 0 || clips[1].clip.size.width != 20)
    throw std::runtime_error("incorrect fragmentation context or physical axis");
}
} // namespace

int main() {
  try {
    gutters();
    partially_used();
    context();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
