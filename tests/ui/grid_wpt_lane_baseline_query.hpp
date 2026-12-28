#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// The conditional declaration only changes this leaf's background, so
// it can be applied after layout using its enclosing query container.
class LaneQueryTarget final : public cgpui::StyledElement {
 public:
  LaneQueryTarget(const cgpui::StyledElement& parent, const Box& b, float minimum)
      : StyledElement(style_for(b)), parent_(parent), normal_(box_color(b, "fill_")),
        matched_(box_color(b, "match_")), minimum_(minimum) {}

  void paint(cgpui::PaintList& list) const override {
    const auto width = parent_.layout_bounds().value().size.width;
    list.fill_rect(layout_bounds().value(), width >= minimum_ ? matched_ : normal_);
  }

 private:
  const cgpui::StyledElement& parent_;
  cgpui::Color normal_, matched_;
  float minimum_;
};

inline std::string lane_baseline_query(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 3)
    throw std::runtime_error("expected a baseline subject and an inline-size query");
  const auto& host = r.boxes.front();
  const auto& first = r.boxes[1];
  const auto& leaf = r.boxes[2];
  const auto p = checked(parse_grid_placement(first.css, r.context));
  const auto tracks = checked(parse_grid_template(css, r.context));
  if (!tracks.lanes || tracks.writing_mode != GridWritingMode::horizontal_tb ||
      p.justify_self != GridAlign::baseline || host.get("min_width") > host.get("max_width"))
    throw std::runtime_error("expected horizontal baseline alignment with a definite clamp");
  GridElement root(tracks);
  auto subject = std::make_unique<StyledElement>(style_for(first));
  configure(*subject, first, p);
  root.children().push_back(std::move(subject));
  Style contained;
  contained.percentage_size.width = 100;
  auto container = std::make_unique<StyledElement>(contained);
  container->children().push_back(std::make_unique<LaneQueryTarget>(*container, leaf, host.get("threshold")));
  root.children().push_back(std::make_unique<StyledElement>(Style{}, std::move(container)));

  // Inline-size containment suppresses only the inline contribution;
  // the normal-flow block extent still participates in stacking.
  const Size fixed{first.get("width"), first.get("height")};
  const GridLaneItem items[]{{p, fixed.width, fixed.width, fixed.width, fixed.height, GridLaneBaseline{0}},
                             {{}, 0, 0, 0, leaf.get("height")}};
  const auto layout = [&](float width) {
    const auto l = checked(layout_grid_lanes(tracks, items, {.available=width}));
    if (!l.columns) throw std::runtime_error("expected percentage column tracks");
    root.set_layout_bounds({{}, {l.grid_size, l.stacking_extent}});
    (void)checked(place_grid_lane_item(tracks, l, 0, *root.children()[0], fixed));
    (void)checked(place_grid_lane_item(tracks, l, 1, *root.children()[1],
                                     {l.areas.at(1).grid_size, leaf.get("height")}));
  };
  const auto clamp = [&](float w) { return std::clamp(w, host.get("min_width"), host.get("max_width")); };
  const float before = clamp(host.get("width"));
  layout(before);
  const auto initial = paint(root);
  // With one fixed item and a contained sibling both intrinsic widths
  // coincide. An unchanged fit-content result must retain the initial
  // subtree rather than repairing an accidental mutation by relayout.
  const auto intrinsic = checked(layout_grid_lanes(tracks, items, {.intrinsic=true}));
  if (initial != paint(root)) throw std::runtime_error("intrinsic sizing changed the retained query");
  const float after = clamp(intrinsic.grid_size);
  if (after != before) layout(after);
  return paint(root);
}

} // namespace grid_wpt
