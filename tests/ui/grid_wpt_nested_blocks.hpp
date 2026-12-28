#pragma once

#include "grid_wpt_bitmap.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

inline std::string nested_blocks(const Request& r) {
  using namespace cgpui;
  GridElement root(checked(parse_grid_template(r.css, r.context)));
  auto nested = std::make_unique<GridElement>(checked(parse_grid_template(r.to, r.context)),
      StyleState{.base = r.boxes.size() == 3 ? style_for(r.boxes[1]) : Style{}});
  LayoutInput input;
  input.constraints.max_size.width = r.boxes.front().values.at("available_width");
  if (r.property == "model-nested-image") {
    const auto asset = bitmap_asset(r);
    auto image = std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset), StyleState{});
    image->set_grid_placement(checked(parse_grid_placement(r.underlying, r.context)));
    nested->children().push_back(std::move(image));
    // A marker-free list item containing one atomic block, with no other
    // inline content. Its intrinsic width can exceed the viewport.
    auto atomic = std::make_unique<StyledElement>(Style{}, std::move(nested));
    root.children().push_back(std::make_unique<StyledElement>(Style{}, std::move(atomic)));
    (void)root.layout_grid(input);
    PaintList list;
    root.paint(list);
    return bitmap_command(r.boxes.front(), asset, list);
  }
  if (r.property != "model-nested-text" || r.boxes.size() != 3 || !r.boxes.back().get("paint_label"))
    throw std::runtime_error("invalid nested text diagram");
  auto paragraph = r.boxes.back();
  measure_paint_label(paragraph);
  nested->children().push_back(std::make_unique<AhemBox>(paragraph, style_for(paragraph)));
  const auto& words = *nested->child();
  if (r.underlying == "append") {
    auto wrapper = std::make_unique<StyledElement>(Style{}, std::move(nested));
    auto item = std::make_unique<StyledElement>(Style{}, std::move(wrapper));
    auto& retained = *item;
    root.children().push_back(std::move(item));
    (void)root.layout_grid(input);
    if (!words.layout_bounds()) throw std::runtime_error("missing pre-edit layout");
    // The empty paragraph's own vertical margins collapse together.
    const auto margin = paragraph.get("margin_top");
    retained.children().push_back(std::make_unique<StyledElement>(Style{}.with_margin({margin, 0, 0, 0})));
  } else if (r.underlying == "direct") {
    root.children().push_back(std::move(nested));
  } else throw std::runtime_error("unexpected nested edit");
  (void)root.layout_grid(input);
  if (words.layout_bounds().value().size.width < paragraph.get("min_content"))
    throw std::runtime_error("overflow-wrap requires a break inside a word");
  return paint(root);
}

} // namespace grid_wpt
