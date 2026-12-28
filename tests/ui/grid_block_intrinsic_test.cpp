#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

class Words final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Words() : StyledElement(Style{}) {}
  float grid_min_content_width(DpiScale) const override { return 56; }
  LayoutOutput layout(LayoutInput input) const override {
    const float height = input.constraints.max_size.width < 180 ? 40 : 20;
    const auto size = constrain_size({180, height}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void reflow(std::string track, std::string placement, float expected) {
  GridElement root(parse_grid_template("display:grid; grid-template-columns:" + track + " auto").value());
  auto nested = std::make_unique<GridElement>(GridTemplate::css());
  nested->children().push_back(std::make_unique<Words>());
  auto& text = *nested->child();
  auto wrapper = std::make_unique<StyledElement>(Style{}, std::move(nested));
  auto item = std::make_unique<StyledElement>(Style{}.with_padding({0, 3, 0, 1}), std::move(wrapper));
  item->set_grid_placement(parse_grid_placement(placement).value());
  auto& block = *item;
  root.children().push_back(std::move(item));
  auto verify = [&](float width) {
    const auto result = root.layout_grid({.constraints={.max_size={400, 400}}});
    if (result.columns.sizes.at(0) != width || text.layout_bounds()->size.width != width-4 ||
        text.layout_bounds()->size.height != (width < 184 ? 40 : 20))
      throw std::runtime_error(track + " " + placement + " got " + result.columns.resolved_css() +
                               " with text width " + std::to_string(text.layout_bounds()->size.width));
  };
  verify(expected);
  block.children().push_back(std::make_unique<StyledElement>(Style{.preferred_size={130, 10}}));
  verify(std::max(expected, 134.0F));
  block.children().back()->set_position(Position::absolute);
  verify(expected);
  block.children().pop_back();
  verify(expected);
}

void lane_child(bool wrap) {
  GridElement root(parse_grid_template("display:grid-lanes;inline-size:min-content",
                                       {.profile=GridCssProfile::lanes}).value());
  auto child = std::make_unique<GridElement>(parse_grid_template(
      "display:grid;grid-template:auto / auto").value());
  child->children().push_back(std::make_unique<Words>());
  auto& text = *child->child();
  if (wrap) root.children().push_back(std::make_unique<StyledElement>(Style{}, std::move(child)));
  else root.children().push_back(std::move(child));
  const auto result = root.layout_grid({.constraints={.max_size={80, 400}}});
  if (result.columns.sizes != std::vector<float>{56} || result.box.size.height != 40 ||
      text.layout_bounds()->size.width != 56)
    throw std::runtime_error("min-content lane got " + result.columns.resolved_css());
}
} // namespace

int main() {
  try {
    reflow("minmax(min-content, 100px)", "", 100);
    reflow("min-content", "", 60);
    reflow("max-content", "", 184);
    reflow("max-content", "width:min-content", 60);
    lane_child(false);
    lane_child(true);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
