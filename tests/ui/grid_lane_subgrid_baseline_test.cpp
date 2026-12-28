#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

class Line final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Line(float at, bool columns) : StyledElement(Style{.preferred_size={20, 20}}), at(at) {
    if (columns) set_grid_placement(parse_grid_placement("writing-mode:vertical-lr").value());
  }
  float grid_min_content_width(DpiScale) const override { return 20; }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool) const override { return at; }
  float at;
};

void shared(bool columns, bool last) {
  const std::string axis = columns ? "grid-template-columns:" : "grid-template-rows:";
  const auto align = std::string(columns ? ";justify-items:" : ";align-items:") +
      (last ? "last baseline" : "baseline");
  GridElement root(parse_grid_template("display:inline grid-lanes;place-content:start;" +
                                         axis + "auto" + align, draft).value());
  auto inner = std::make_unique<GridElement>(parse_grid_template(axis + "subgrid" + align).value());
  auto line = std::make_unique<Line>(16, columns);
  auto& direct = *line;
  root.children().push_back(std::move(line));
  inner->children().push_back(std::make_unique<Line>(6, columns));
  const auto& nested = *inner->children().front();
  root.children().push_back(std::move(inner));
  for (float at : {16.F, 2.F, 6.F, 16.F}) {
    direct.at = at;
    const float breadth = at < 6 ? 26 - at : 14 + at;
    for (bool capture : {false, true}) {
      const auto size = capture ? root.layout_grid({}).box.size : root.layout({}).size;
      const auto d = direct.layout_bounds().value().origin;
      const auto n = nested.layout_bounds().value().origin;
      const auto w = root.children().back()->layout_bounds().value();
      if ((columns ? size.width : size.height) != breadth ||
          (columns ? w.size.width : w.size.height) != breadth ||
          (columns ? w.origin.x : w.origin.y) != 0 ||
          (columns ? d.x - n.x : d.y - n.y) != 6 - at)
        throw std::runtime_error("lane and subgrid did not share the sizing and placement shim");
    }
  }
}

void actual_slot() {
  GridElement root(parse_grid_template("display:grid-lanes;grid-template-rows:40px 40px;"
                                        "align-items:baseline;fit-tolerance:0px", draft).value());
  root.children().push_back(std::make_unique<Line>(16, false));
  auto inner = std::make_unique<GridElement>(parse_grid_template(
      "grid-template-rows:subgrid;align-items:baseline").value());
  inner->children().push_back(std::make_unique<Line>(6, false));
  const auto& nested = *inner->children().front();
  root.children().push_back(std::move(inner));
  (void)root.layout_grid({});
  const auto y = root.children().back()->layout_bounds()->origin.y;
  // place_layout translates descendants into the same frame as the root.
  if (y != 40 || nested.layout_bounds()->origin.y != y)
    throw std::runtime_error("hypothetical occupants shifted the final baseline");
}
} // namespace

int main() {
  try {
    for (bool columns : {true, false})
      for (bool last : {true, false}) shared(columns, last);
    actual_slot();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
