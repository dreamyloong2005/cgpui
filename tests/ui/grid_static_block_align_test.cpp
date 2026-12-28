#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void aligned(const char* css, Rect expected, bool overflow = false) {
  auto p = parse_grid_placement(std::string("grid-area:1/1/2/2;") + css).value();
  auto item = div().absolute().grid_placement(p);
  auto child = overflow ? std::move(item).size(80, 18).build()
                        : std::move(item).w_pct(50).h_pct(50).build();
  const auto& abs = *child;
  auto outer = parse_grid_template("grid:20px 40px / 30px 50px;place-items:end").value();
  auto host = parse_grid_placement("grid-area:2/2;place-self:stretch").value();
  auto root = div().grid_template(outer).p(5)
      .child(div().grid_placement(host).p(3).child(div().size(6, 7))
          .child(std::move(child))).build();
  (void)root->layout({});
  const auto box = abs.layout_bounds().value();
  if (box.origin.x != expected.origin.x || box.origin.y != expected.origin.y ||
      box.size.width != expected.size.width || box.size.height != expected.size.height)
    throw std::runtime_error(std::string(css) + ": got " + std::to_string(box.origin.x) + ", " +
        std::to_string(box.origin.y) + " " + std::to_string(box.size.width) + "x" +
        std::to_string(box.size.height));
}

class Run final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Run(const char* css) : StyledElement(Style{}) {
    set_position(Position::absolute);
    set_grid_placement(parse_grid_placement(css).value());
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  LayoutOutput layout(LayoutInput input) const override {
    const Size size = constrain_size({250, 10}, input.constraints);
    set_layout_bounds({.size = size});
    return {.size = size};
  }
};

void fit(const char* css, float origin, float width) {
  auto child = std::make_unique<Run>(css);
  const auto& abs = *child;
  auto root = div().grid_template(parse_grid_template("grid:40px / 20px 30px 150px").value())
      .child(div().col_start(2).child(std::move(child))).build();
  (void)root->layout({});
  const auto box = abs.layout_bounds().value();
  if (box.origin.x != origin || box.size.width != width)
    throw std::runtime_error(std::string(css) + " fit: got " + std::to_string(box.origin.x) +
        "/" + std::to_string(box.size.width));
}
} // namespace

int main() {
  try {
    // The static-position rectangle is 44x0 at (38,35), independent of
    // the 30x20 containing block at (5,5) and its place-items:end.
    aligned("", {{38, 35}, {15, 10}});
    aligned("place-self:center", {{52.5F, 30}, {15, 10}});
    aligned("place-self:end", {{67, 25}, {15, 10}});
    aligned("place-self:center;left:2px", {{7, 30}, {15, 10}});
    aligned("place-self:center;bottom:2px", {{52.5F, 13}, {15, 10}});
    aligned("place-self:center", {{20, 26}, {80, 18}}, true);
    aligned("place-self:unsafe end", {{2, 17}, {80, 18}}, true);
    // The 80px margin box can cover the IMCB [5,82] from x=2
    // without overflowing the Grid's original padding box [0,90].
    aligned("place-self:safe end", {{2, 17}, {80, 18}}, true);
    fit("justify-self:start", 20, 180);
    fit("justify-self:center", 0, 70);
    fit("justify-self:end", 0, 50);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
