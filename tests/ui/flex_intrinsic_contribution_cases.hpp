#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <stdexcept>

namespace contribution_cases {
using namespace cgpui;

class Run final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Run(float em) : StyledElement(Style{}), em_(em) {}
  float grid_min_content_width(DpiScale) const override { return em_; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return em_; }
  LayoutOutput layout(LayoutInput input) const override {
    return {.size=constrain_size({3 * em_, em_}, input.constraints)};
  }
 private:
  float em_;
};

enum class Floor { content, zero, scroll };
inline void check(bool row, GridItemSizing kind, float em, float basis, float preferred,
                  Floor floor, float expected) {
  FlexElement root(FlexStyle{.direction=row ? FlexFlow::row : FlexFlow::column});
  GridPlacement sizing;
  (row ? sizing.limits.width_keyword : sizing.limits.height_keyword) = kind;
  root.set_grid_placement(sizing);
  auto run = std::make_unique<Run>(em);
  run->set_flex_item({.basis={FlexBasisKind::length, basis}});
  GridPlacement p;
  if (preferred > 0) (row ? p.limits.width : p.limits.height) = GridItemLimit{preferred};
  if (floor == Floor::scroll) (row ? p.scrollable_x : p.scrollable_y) = true;
  if (floor == Floor::zero) (row ? p.limits.min_width : p.limits.min_height) = GridItemLimit{0};
  run->set_grid_placement(p);
  root.append_child(std::move(run));
  const auto outer = root.layout({}).size;
  const auto item = root.children().front()->layout_bounds()->size;
  if ((row ? outer.width : outer.height) != expected || (row ? item.width : item.height) != expected)
    throw std::runtime_error("intrinsic contribution and flexed size must respect the used automatic minimum");
}

inline void run() {
  for (auto k : {GridItemSizing::min_content, GridItemSizing::max_content}) {
    for (float scale : {0.5f, 1.f, 3.f}) {
      for (bool row : {true, false}) {
        for (float p : {0.f, 4.f, 15.f}) {
          // §4.5: the specified suggestion, not the basis, caps the content floor.
          check(row, k, 10*scale, 2*scale, p*scale, Floor::content, (p == 4 ? 4 : 10)*scale);
          for (auto floor : {Floor::zero, Floor::scroll})
            check(row, k, 10*scale, 2*scale, p*scale, floor, 2*scale);
        }
      }
      // §9.9.3: the contribution need not equal the specified suggestion.
      check(false, k, 10*scale, 20*scale, 4*scale, Floor::content, 10*scale);
    }
  }
}
} // namespace contribution_cases
