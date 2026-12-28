#include "flex_wpt_relayout.hpp"
#include "flex_wpt_hit.hpp"

#include <iostream>
#include <stdexcept>

namespace {

void check_update() {
  std::istringstream initial("- 1 1 width 60 - 2 0 width 10 height 20");
  std::vector<cgpui::Element*> nodes;
  auto tree = flex_wpt::read_node(initial, nodes, 0);
  (void)tree->layout({});
  const auto previous = nodes;
  if (nodes.size() != 2 || nodes[1]->layout_bounds()->size.width != 10)
    throw std::runtime_error("initial layout");

  // Change both widths, then append an item. Neither old object is replaced.
  std::istringstream changed("- 1 2 width 80 - 2 0 width 30 height 20 - 2 0 width 10 height 20");
  nodes.clear();
  flex_wpt::update_node(changed, *tree, nodes, 0);
  (void)tree->layout({});
  if (nodes.size() != 3 || nodes[0] != previous[0] || nodes[1] != previous[1] ||
      nodes[0]->layout_bounds()->size.width != 80 || nodes[1]->layout_bounds()->size.width != 30 ||
      nodes[2]->layout_bounds()->origin.x != 30)
    throw std::runtime_error("live style update and append");
}

void check_text() {
  const std::string run = "-1 -1 - 1 1 width 100 - 1 1 flex 1 "
                          "- 4 0 text_anonymous 1 monospace 1 text_em 8 text_char_0 68 ";
  if (flex_wpt::layout_query(run) != flex_wpt::relayout_query(run + run))
    throw std::runtime_error("retained anonymous run changed metrics");
  if (flex_wpt::layout_query("-1 -1 - 6 0 measure_text 1 line_height 12 space_width 10 "
                             "min_content 30 max_content 30 word_0 30") != "0 0 30 12 ")
    throw std::runtime_error("plain text control");
  if (flex_wpt::layout_query("-1 -1 - 7 0 measure_text 1 measure_baseline 1 line_height 12 "
                             "space_width 10 min_content 30 max_content 30 word_0 30") != "0 9 30 12 ")
    throw std::runtime_error("isolated text baseline");
  const std::string row = "-1 -1 - 1 1 width 80 - 5 0 line_height 10 space_width 10 "
                          "min_content 30 max_content 30 word_0 30 ";
  const std::string changed = "-1 -1 - 1 1 width 80 - 6 0 line_height 10 space_width 10 "
                              "min_content 50 max_content 90 word_0 30 word_1 50";
  if (flex_wpt::layout_query(row) != "0 0 80 10 0 0 30 10 " ||
      flex_wpt::relayout_query(row + changed) != "0 0 80 20 0 0 80 20 ")
    throw std::runtime_error("Ahem wrapping after a text mutation");
  if (flex_wpt::relayout_query(row + changed + " -1 -1 - 1 0 width 80") != "0 0 80 0 ")
    throw std::runtime_error("removing a child after relayout");
  try {
    (void)flex_wpt::relayout_query(row + "-1 -1 - 1 0 width 80 extra");
  } catch (const std::runtime_error&) {
    return;
  }
  throw std::runtime_error("trailing input accepted");
}

void check_grid() {
  const std::string row = "-1 -1 - 1 1 width 90 ";
  // "grid-template-rows:30px" then "grid-template-rows:40px".
  const std::string prefix = "677269642d74656d706c6174652d726f77733a";
  const std::string suffix = "307078 1 1 grid 1 - 3 0 grid_item 1 inline_atom_em 10 atom_lines 2 ";
  const auto first = row + prefix + "33" + suffix;
  const auto second = row + prefix + "34" + suffix;
  if (flex_wpt::layout_query(first) != "0 0 90 30 0 0 10 30 0 0 10 30 " ||
      flex_wpt::relayout_query(first + second) != "0 0 90 40 0 0 10 40 0 0 10 40 ")
    throw std::runtime_error("native grid tracks inside a live flex item");
}

} // namespace

int main() {
  try {
    check_update();
    check_text();
    check_grid();
    const std::string hit = "15 5 -1 -1 - 1 2 width 60 - 2 0 width 20 height 10 - ";
    if (flex_wpt::hit_query(hit + "3 0 width 20 height 10 margin_left -10") != "2" ||
        flex_wpt::hit_query(hit + "3 0 width 20 height 10 margin_left 0") != "1")
      throw std::runtime_error("hit test must query the native tree");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
