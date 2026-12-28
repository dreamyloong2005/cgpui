#include "cgpui/ui/element_builder_core.hpp"
#include "flex_cyclic_edge_cases.hpp"
#include "flex_cyclic_size_cases.hpp"
#include "flex_intrinsic_gap_cases.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void automatic_inline_size(bool vertical, bool wrap) {
  FlexStyle css;
  css.writing_mode = vertical ? FlexWritingMode::vertical_lr : FlexWritingMode::horizontal_tb;
  css.inline_flex = !vertical;
  css.wrap = wrap ? FlexWrap::wrap : FlexWrap::nowrap;
  css.row_gap_percent = 20;
  css.column_gap_percent = 10;
  auto tree = div().css_flex(css)
      .child(div().size(50, 50).flex_shrink(0))
      .child(div().size(50, 50).flex_shrink(0)).build();
  const auto size = tree->layout({}).size;
  const auto pos = dynamic_cast<const FlexElement&>(*tree).children().back()->layout_bounds()->origin;
  if ((vertical ? size.height : size.width) != 100 ||
      (vertical ? size.width : size.height) != (wrap ? 100 : 50) ||
      (vertical ? pos.y : pos.x) != (wrap ? 0 : 60) ||
      (vertical ? pos.x : pos.y) != (wrap ? 50 : 0))
    throw std::runtime_error("percentage gap in intrinsic inline and automatic block sizes");
}
} // namespace

int main() try {
  cyclic_size_cases::run();
  intrinsic_gap_cases::run();
  for (bool vertical : {false, true}) {
    cyclic_edge_cases::cyclic_edges(vertical);
    for (bool wrap : {false, true}) automatic_inline_size(vertical, wrap);
  }
} catch (const std::exception& ex) {
  std::cerr << ex.what() << '\n';
  return 1;
}
