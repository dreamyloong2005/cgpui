#pragma once

#include "grid_wpt_algorithm_prose.hpp"
#include "grid_wpt_items.hpp"

namespace grid_wpt {

// A no-repeat, constant-color gradient with a definite background-size
// only covers the intersection of the tile with the final padding box.
class SolidGradient final : public cgpui::StyledElement {
 public:
  explicit SolidGradient(const Box& b) : StyledElement(style_for(b)), b_(b) {}

  void paint(cgpui::PaintList& list) const override {
    auto bounds = layout_bounds().value();
    bounds.size.width = std::min(bounds.size.width, b_.get("tile_width"));
    bounds.size.height = std::min(bounds.size.height, b_.get("tile_height"));
    list.fill_rect(bounds, box_color(b_, "tile_"));
  }

 private:
  Box b_;
};

inline std::string algorithm_layout(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2)
    throw std::runtime_error("expected a nonempty track sizing test");
  if (r.property == "algorithm-prose") return algorithm_prose(r, css);
  Images images;
  if (r.property == "algorithm-append") {
    std::size_t i = 1;
    float y = 0;
    PaintList list;
    while (i < r.boxes.size()) {
      const auto& b = r.boxes[i];
      auto grid = build_item(r, i, images);
      if (!dynamic_cast<GridElement*>(grid.get())) throw std::runtime_error("expected block Grid");
      const auto size = grid->layout({}).size;
      if (size.width != b.get("width") || size.height != b.get("height"))
        throw std::runtime_error("unexpected block Grid size");
      grid->place_layout({{0, y}, size});
      grid->paint(list);
      y += size.height;
    }
    return paint_commands(list, images);
  }
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  const auto& child = r.boxes[1];
  std::size_t i = 1;
  LayoutInput input;
  input.constraints.max_size.width = b.get("available_width");
  if (r.property == "algorithm-canvas") {
    if (!child.get("image_canvas") || r.boxes.size() != 2 || b.get("final_height") <= 0)
      throw std::runtime_error("expected transparent canvas in a resized inline Grid");
    root.children().push_back(build_item(r, i, images));
    (void)root.layout_grid(input);
    if (!root.children().front()->layout_bounds() || paint(root, images).empty())
      throw std::runtime_error("missing initial auto-height layout");
    input.constraints.max_size.height = input.constraints.min_size.height = b.get("final_height");
  } else if (r.property == "algorithm-tile" && r.boxes.size() == 3) {
    auto tile = std::make_unique<SolidGradient>(child);
    configure(*tile, child, checked(parse_grid_placement(child.css, r.context)));
    root.children().push_back(std::move(tile));
    ++i;
    root.children().push_back(build_item(r, i, images));
  } else if (r.property == "algorithm-atom" && r.boxes.size() == 2) {
    const auto metrics = measure_text("M", {}, child.get("text_em")).line_metrics;
    Box text = child;
    const float at = std::max(metrics.baseline, child.get("inline_height"));
    text.values["baseline_y"] = at;
    text.values["line_height"] = at + metrics.line_height - metrics.baseline;
    text.values["min_content"] = text.values["max_content"] = child.get("inline_width");
    auto line = std::make_unique<AhemBox>(text, style_for(child));
    configure(*line, child, checked(parse_grid_placement(child.css, r.context)));
    root.children().push_back(std::move(line));
  } else throw std::runtime_error("unknown sizing host");
  (void)root.layout_grid(input);
  return paint(root, images);
}

} // namespace grid_wpt
