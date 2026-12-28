#include "flex_wpt_relayout.hpp"
#include "flex_wpt_manual_label_cases.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void check(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}

void live_controls() {
  const std::string field = "- 6 0 editor_em 12 editor_cols 3 editor_rows 1 editor_family_0 65 "
                            "editor_family_1 66 editor_char_0 ";
  std::istringstream initial("- 1 2 width 200 " + field + "65 - 1 0 pending_image 1");
  std::vector<Element*> nodes;
  auto tree = flex_wpt::read_node(initial, nodes, 0);
  const auto before = nodes;
  const auto& editor = dynamic_cast<TextInputElement&>(*nodes.at(1));
  const auto& image = dynamic_cast<ImageElement&>(*nodes.at(2));
  const auto* model = editor.model();
  check(editor.text() == "A" && image.asset().logical_size.width == 0, "initial assets");
  (void)tree->layout({});
  std::istringstream changed("- 1 2 width 200 " + field + "66 - 2 0 image_width 47 image_height 31");
  nodes.clear();
  flex_wpt::update_node(changed, *tree, nodes, 0);
  (void)tree->layout({});
  check(nodes == before && editor.model() == model && editor.text() == "B", "live text model");
  check(image.asset().logical_size.width == 47 && image.layout_bounds()->size.height == 31,
        "image load updates the original element");
}

void disappear() {
  const std::string parent = "-1 -1 - 1 1 width 100 - 2 1 width 80 height 20 ";
  const auto initial = parent + "- 3 0 absolute 1 width 80 height 50 ";
  const auto changed = parent + "- 1 0 no_box 1 ";
  check(flex_wpt::layout_query(initial) == "0 0 100 20 0 0 80 20 0 0 80 50 ", "initial absolute box");
  check(flex_wpt::relayout_query(initial + changed) == "0 0 100 20 0 0 80 20 0 0 0 0 ",
        "CSSOM View returns zero for an element without a principal box");
  try {
    (void)flex_wpt::relayout_query(parent + "- 0 0 " + changed);
  } catch (const std::runtime_error&) {
    return;
  }
  throw std::runtime_error("accepted an unsupported in-flow removal");
}

void table_update() {
  const std::string prefix = "-1 -1 - 1 1 width 200 - 2 1 table_role 1 border_right ";
  const std::string initial = prefix + "5 - 1 0 table_role 2 ";
  const std::string text = "- 5 0 line_height 10 space_width 5 min_content 30 max_content 30 word_0 30 ";
  auto result = flex_wpt::relayout_query(initial + prefix + "15 - 1 1 table_role 2 " + text);
  check(result == "0 0 200 10 0 0 45 10 0 0 30 10 0 0 30 10 ", "live table border and cell update");
  const std::string row = "-1 -1 - 1 1 width 100 - 2 2 table_role 1 width 100 - 2 0 table_role 2 width 100 ";
  auto live = flex_wpt::relayout_query(row + "- 1 0 table_role 2 " + row + "- 1 1 table_role 2 " + text);
  check(live == "0 0 100 10 0 0 100 10 0 0 70 10 70 0 30 10 70 0 30 10 ",
        "empty cell's preferred width must yield to the next cell's minimum");
  try {
    (void)flex_wpt::relayout_query(initial + prefix + "15 - 1 0 table_role 3");
  } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("table role changes require a new principal box");
}

void shared_style() {
  // writing-mode:sideways-lr;align-self:self-start starts at the bottom, unlike vertical-lr.
  const auto sideways = "-1 -1 - 2 1 height 60 width 100 "
                        "77726974696e672d6d6f64653a73696465776179732d6c723b616c69676e2d73656c663a73656c662d7374617274"
                        " 2 0 height 10 width 20";
  check(flex_wpt::layout_query(sideways) == "0 0 100 60 0 50 20 10 ", "lost sideways item direction");
  // The grid establishes a track, and as a Flex item it receives the remaining space.
  const auto grid = "-1 -1 - 1 2 width 90 646973706c61793a677269643b677269642d74656d706c6174652d726f77733a333070783b666c65782d67726f773a313b666c65782d736872696e6b3a303b666c65782d62617369733a31307078"
                    " 1 0 grid 1 - 2 0 width 30 height 20";
  check(flex_wpt::layout_query(grid) == "0 0 90 30 0 0 60 30 60 0 30 20 ",
        "grid tracks must not discard the item's flex declarations");
}

} // namespace

int main() try {
  live_controls();
  table_update();
  disappear();
  shared_style();
  flex_wpt::manual_checks::margin_and_order();
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
