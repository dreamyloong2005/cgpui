#include "cgpui/ui/element_builder_core.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void check(FlexWritingMode mode, FlexFlow flow) {
  const bool vertical = mode != FlexWritingMode::horizontal_tb;
  FlexStyle css{.direction=flow, .writing_mode=mode, .empty_line_height=23};
  FlexElement root(css);
  const auto block = [&] {
    const auto size = root.layout({}).size;
    return vertical ? size.width : size.height;
  };
  if (block() != 23) throw std::runtime_error("empty editable block must reserve a line");
  root.append_child(div().absolute().size(74, 74).build());
  if (block() != 23) throw std::runtime_error("out-of-flow child does not suppress the line");
  root.append_child(div().size(9, 9).build());
  if (block() != 9) throw std::runtime_error("in-flow child replaces the empty line");
  (void)root.remove_child(1);
  if (block() != 23) throw std::runtime_error("line must return after removal");
  root.set_box_style(Style{}.with_preferred_size({12, 12}));
  if (block() != 12) throw std::runtime_error("empty line must respect a definite block size");
  root.set_box_style({});
  css.empty_line_height = 0;
  root.set_css_style(css);
  if (block() != 0) throw std::runtime_error("non-editable box has no implicit line");
}
} // namespace

int main() try {
  for (auto mode : {FlexWritingMode::horizontal_tb, FlexWritingMode::vertical_rl, FlexWritingMode::vertical_lr})
    for (auto flow : {FlexFlow::row, FlexFlow::column}) check(mode, flow);
} catch (const std::exception& ex) {
  std::cerr << ex.what() << '\n';
  return 1;
}
