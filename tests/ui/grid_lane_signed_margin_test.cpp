#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/paint.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

void check(bool row, bool reverse) {
  const std::string track = row ? "rows:40px" : "columns:40px";
  const auto text = "display:grid-lanes;grid-template-" + track + ";gap:5px;grid-lanes-direction:" +
                    (row ? "row" : "column") + (reverse ? " fill-reverse" : "");
  GridElement root(parse_grid_template(text, draft).value());
  for (float extent : {80.F, 15.F, 20.F}) {
    Style s;
    s.preferred_size = row ? Size{extent, 40} : Size{40, extent};
    if (extent == 15) {
      (row ? s.margin.left : s.margin.top) = -60;
      (row ? s.margin.right : s.margin.bottom) = -10;
      s.background_color = rgb(10, 20, 30);
    }
    root.children().push_back(std::make_unique<StyledElement>(s));
  }
  for (int run = 0; run < 2; ++run) {
    const auto frame = root.layout_grid({}).box.size;
    if ((row ? frame.width : frame.height) != 110)
      throw std::runtime_error("negative packing contribution must still advance by the gap");
    const auto& child = static_cast<const StyledElement&>(*root.children()[1]);
    const auto& m = child.style_state().base.margin;
    PaintList list;
    child.paint(list);
    if (list.commands().size() != 1 || (row ? m.left : m.top) != -60 ||
        (row ? m.right : m.bottom) != -10)
      throw std::runtime_error("signed margin lost its fill or changed the authored style");
    const auto& [p, size] = list.commands().front().solid_rect.rect;
    if ((row ? p.x : p.y) != (reverse ? 20 : 25) || (row ? size.width : size.height) != 15)
      throw std::runtime_error("zero packing size must preserve the physical border box");
  }
}
} // namespace

int main() {
  try {
    for (bool row : {false, true}) for (bool reverse : {false, true}) check(row, reverse);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
