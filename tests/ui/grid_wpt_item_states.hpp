#pragma once

#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_display.hpp"

namespace grid_wpt {

inline std::string display_items(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  if (r.kind != "reftest" || r.boxes.size() < 3)
    throw std::runtime_error("expected Ahem spans");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(frame)});
  configure(root, frame, {});
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& b = r.boxes[i];
    const auto display = checked(grid_item_display(b.css));
    if (display == "none") continue;
    if (display != "block" || !b.get("max_content") || !b.values.contains("glyph_r"))
      throw std::runtime_error("unexpected Grid item display or text");
    auto box = std::make_unique<AhemBox>(b, style_for(b));
    configure(*box, b, {});
    root.children().push_back(std::move(box));
  }
  LayoutInput input;
  auto& width = input.constraints.max_size.width;
  width = frame.get("available_width", width);
  (void)root.layout_grid(input);
  if (frame.get("body_strut")) align_inline_grid(root);
  return paint(root);
}

// Force the two offsetHeight reads on the same tree, then restore the
// original declarations. Compare final paint with a separate static Grid.
inline std::string toggle_left(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  if (r.kind != "reftest" || r.boxes.size() != 10)
    throw std::runtime_error("expected nine relative items");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(frame)});
  configure(root, frame, {});
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  if (root.children().size() != 9) throw std::runtime_error("nested relative item");
  (void)root.layout_grid({});
  const auto update = [&](bool restore) {
    std::vector<float> positions;
    for (std::size_t i = 0; i < root.children().size(); ++i) {
      const auto& b = r.boxes[i+1];
      auto& item = *root.children()[i];
      if (!b.get("offset_target")) continue;
      positions.push_back(item.layout_bounds().value().origin.x);
      auto stage = b;
      if (!restore) {
        stage.css = r.underlying;
        stage.values["left"] = 0;
      }
      configure(item, stage, checked(parse_grid_placement(stage.css, r.context)));
    }
    (void)root.layout_grid({});
    if (positions.empty()) throw std::runtime_error("missing offset targets");
    std::size_t j = 0;
    for (std::size_t i = 0; i < root.children().size(); ++i)
      if (r.boxes[i+1].get("offset_target") &&
          root.children()[i]->layout_bounds().value().origin.x == positions.at(j++))
        throw std::runtime_error("stale relative position");
  };
  update(false);
  update(true);
  return paint(root);
}
} // namespace grid_wpt
