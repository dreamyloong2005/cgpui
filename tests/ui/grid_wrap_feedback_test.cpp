#include "grid_test_support.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid 2 §12.1: a column-wrapping flex item can change its inline
// contribution after Grid has assigned its block-axis area.
void check(FlexStyle flow, std::string rows, std::string css, float width, std::string nested = {}) {
  flow.column_gap = 3;
  auto item = std::make_unique<FlexElement>(flow);
  item->set_grid_placement(parse_grid_placement(css).value());
  for (int i = 0; i < 4; ++i) {
    auto child = std::make_unique<StyledElement>(Style{.preferred_size={15, 20}});
    child->set_flex_item({.shrink=0});
    item->append_child(std::move(child));
  }
  const auto* flex = item.get();
  AnyElement content = std::move(item);
  if (!nested.empty())
    content = grid().grid_template(parse_grid_template("grid:" + nested).value())
        .child(std::move(content)).build();
  auto root = grid().grid_template(parse_grid_template("grid:" + rows + " / max-content").value())
      .h(40).child(std::move(content)).build();
  const auto result = grid_test::grid_node(root).layout_grid({});
  if (result.columns.sizes.at(0) != width || flex->layout_bounds()->size.width != width)
    throw std::runtime_error(rows + " " + nested + " " + css + " expected " + std::to_string(width) +
                             " got " + result.columns.resolved_css());
}

} // namespace

int main() {
  try {
    const FlexStyle column{.direction=FlexFlow::column, .wrap=FlexWrap::wrap};
    const FlexStyle reverse{.direction=FlexFlow::column_reverse, .wrap=FlexWrap::wrap_reverse};
    for (auto flow : {column, reverse}) {
      check(flow, "40px", "", 33);
      check(flow, "minmax(0,1fr)", "", 33);
      check(flow, "50%", "", 69);
      check(flow, "1fr", "", 15);
      check(flow, "100px", "", 15);
      check(flow, "0px", "", 69);
      check(flow, "40px", "height:50%", 69);
      check(flow, "40px", "align-self:start", 15);
      for (const auto& nested : {"minmax(0,1fr) / max-content", "minmax(0,1fr) / subgrid",
                                 "subgrid / max-content", "subgrid / subgrid"}) {
        check(flow, "40px", "", 33, nested);
        check(flow, "minmax(0,1fr)", "", 33, nested);
      }
    }
    check({.direction=FlexFlow::column}, "40px", "", 15);
    check({.wrap=FlexWrap::wrap}, "40px", "", 69);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
