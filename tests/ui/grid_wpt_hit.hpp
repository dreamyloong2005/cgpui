#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <limits>

namespace grid_wpt {

// The only descendant of the first item is a left float. With no other
// content or insets its start corner is the ordinary stack origin, but
// its fixed block size can overflow its containing block. The percentage
// width still uses the containing block's actual native allocation.
class LoneLeftFloat final : public cgpui::StyledElement {
 public:
  using StyledElement::StyledElement;

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    input.constraints.max_size.height = std::numeric_limits<float>::infinity();
    return StyledElement::layout(input);
  }
};

inline std::string grid_hit(const Request& r) {
  using namespace cgpui;
  if (r.boxes.size() != 4 || r.boxes[1].get("float_host") != 1 ||
      r.boxes[1].get("child_count") != 1 || r.boxes[2].get("height") <= 0 ||
      r.boxes[2].get("width_percent") <= 0 || r.boxes[2].get("width_percent") > 100)
    throw std::runtime_error("expected a single fixed-height left float");
  const auto& b = r.boxes[0];
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base = style_for(b)});
  root.assign_id({1});
  auto child = std::make_unique<LoneLeftFloat>(style_for(r.boxes[2]));
  child->assign_id({3});
  auto host = std::make_unique<StyledElement>(style_for(r.boxes[1]), std::move(child));
  host->assign_id({2});
  configure(*host, r.boxes[1], checked(parse_grid_placement(r.boxes[1].css, r.context)));
  root.children().push_back(std::move(host));
  auto sibling = std::make_unique<StyledElement>(style_for(r.boxes[3]));
  sibling->assign_id({4});
  configure(*sibling, r.boxes[3], checked(parse_grid_placement(r.boxes[3].css, r.context)));
  root.children().push_back(std::move(sibling));
  (void)root.layout({});
  const Point point{b.get("hit_x"), b.get("hit_y")};
  // A clipped float or a missing sibling must not give a vacuous pass.
  if (root.children()[0]->hit_test(point).value != 3 ||
      root.children()[1]->hit_test(point).value != 4)
    throw std::runtime_error("expected overlapping float and grid sibling");
  return std::to_string(root.hit_test(point).value);
}

} // namespace grid_wpt
