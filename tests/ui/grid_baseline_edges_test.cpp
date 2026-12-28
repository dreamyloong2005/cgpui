#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A single vertical line whose alphabetic baseline lies a fifth of the
// line width from its physical left edge, independent of block flow.
class VerticalLine final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  VerticalLine(Style box, float em, bool rl, bool right) : StyledElement(box), em_(em) {
    const bool last = right != rl;
    const std::string css = rl ? "writing-mode:vertical-rl;" : "writing-mode:vertical-lr;";
    set_grid_placement(parse_grid_placement(css + (last
        ? "align-content:last baseline;place-self:self-end"
        : "align-content:baseline;place-self:self-start")).value());
  }

  float grid_min_content_width(DpiScale) const override {
    const auto& s = style();
    return em_ + s.margin.left + s.margin.right + s.padding.left + s.padding.right;
  }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool width) const override {
    if (!width) return {};
    return style().margin.left + style().padding.left + em_ / 5;
  }
  LayoutOutput layout(LayoutInput input) const override {
    const auto size = constrain_size({grid_min_content_width(input.scale), 10}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }

 private:
  float em_;
};

void check(const char* css, bool rl, bool peer_rl, bool right) {
  GridElement grid(parse_grid_template(css).value());
  Style box;
  box.margin = {.right=9, .left=4};
  box.padding = {.right=2, .left=6};
  auto& items = grid.children();
  items.push_back(std::make_unique<VerticalLine>(box, 20, rl, right));
  items.push_back(std::make_unique<VerticalLine>(Style{}, 40, peer_rl, right));
  const auto& a = dynamic_cast<const VerticalLine&>(*items[0]);
  const auto& b = dynamic_cast<const VerticalLine&>(*items[1]);
  for (int i = 0; i < 2; ++i) {
    (void)grid.layout_grid({});
    // CSS Align §§5.4, 9.3: align both the requested margin edge and
    // the baseline. Left distances 14 and 8 need a 6px shim on the peer;
    // right distances 27 and 32 need a 5px shim on the first item.
    const auto& p = a.style().padding;
    const auto& q = b.style().padding;
    if (p.left != 6 || p.right != (right ? 7 : 2) || q.left != (right ? 0 : 6) || q.right ||
        a.style_state().base.padding.right != 2 || b.style_state().base.padding.left)
      throw std::runtime_error("incorrect padding or mutated authored edge");
    for (const auto* item : {&a, &b}) {
      const auto [origin, size] = item->layout_bounds().value();
      const bool last = right != (item == &a ? rl : peer_rl);
      if (origin.x != (right ? 100 - size.width : 0) ||
          origin.x + item->grid_baseline(size, {}, last, true).value() != (right ? 68 : 14))
        throw std::runtime_error("misaligned physical margin edge or content baseline");
    }
  }
}
} // namespace

int main() {
  try {
    for (auto css : {"grid:10px 10px / 100px",
                     "grid:100px / 10px 10px;writing-mode:vertical-lr;text-orientation:sideways",
                     "grid:100px / 10px 10px;writing-mode:vertical-rl;text-orientation:sideways"})
      for (bool rl : {false, true})
        for (bool peer : {false, true})
          for (bool right : {false, true}) check(css, rl, peer, right);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
