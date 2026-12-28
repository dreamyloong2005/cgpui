#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_flex_item.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
  using namespace cgpui;
  using Axis = GridFlexAxis;
  try {
    auto p = parse_grid_placement("width:80px;aspect-ratio:2").value();
    const auto check = [&](Axis axis, float basis, float content, float expected) {
      if (grid_flex_hypothetical_size(p, axis, basis, content).value() != expected)
        throw std::runtime_error("incorrect hypothetical flex size");
    };
    p.scrollable_x = true;
    check(Axis::height, 0, 30, 40); // transferred size
    check(Axis::height, 0, 55, 55); // content size
    check(Axis::height, 70, 30, 70);
    p.scrollable_y = true;
    check(Axis::height, 0, 55, 0);
    check(Axis::height, 10, 55, 10);
    p.limits.min_height = GridItemLimit{35};
    p.limits.max_height = GridItemLimit{25};
    check(Axis::height, 10, 55, 35);
    p = parse_grid_placement("height:50px;max-height:35px;aspect-ratio:2").value();
    check(Axis::width, 0, 95, 70);
    p.limits.min_height = GridItemLimit{60};
    check(Axis::width, 0, 20, 120);
    p.limits.width = GridItemLimit{65};
    check(Axis::width, 0, 95, 65);
    p.limits.max_width = GridItemLimit{40};
    check(Axis::width, 90, 95, 40);
    p.limits.min_width = GridItemLimit{0};
    check(Axis::width, 20, 95, 20);
    p.limits.min_width.reset();
    p.aspect_ratio = GridAspectRatio{0, 4};
    check(Axis::width, 0, 12, 12);
    p.zeros.min_width = true;
    check(Axis::width, 0, 12, 0);
    p.zeros.min_width = false;
    p.limits.width.reset();
    p.zeros.width = true;
    check(Axis::width, 0, 12, 0);
    p.limits.width = GridItemLimit{0, 50};
    if (grid_flex_hypothetical_size(p, Axis::height, 0, 15) ||
        grid_flex_hypothetical_size({}, Axis::height, -1, 15) ||
        grid_flex_hypothetical_size({}, Axis::width, 0, std::numeric_limits<float>::infinity()))
      throw std::runtime_error("accepted an unresolved or invalid flex measurement");
    for (const auto css : {"width:fit-content", "height:stretch", "min-width:min-content",
                           "min-height:min-content;aspect-ratio:2"})
      if (grid_flex_hypothetical_size(parse_grid_placement(css).value(), Axis::width, 0, 15))
        throw std::runtime_error("accepted an unresolved intrinsic flex measurement");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
