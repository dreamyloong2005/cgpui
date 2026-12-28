#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"
#include "grid_wpt_anonymous.hpp"

namespace grid_wpt {

// CGPUI supplies the collapsed text. Shape and paint the surviving words
// with the same native font as the independently constructed block.
inline cgpui::AnyElement anonymous_run(std::string text) {
  if (text.empty() || text.size() > 64) throw std::runtime_error("invalid anonymous text length");
  Box b;
  b.values = {{"paint_label", 1}, {"text_em", 16}};
  for (std::size_t i = 0; i < text.size(); ++i) b.values["text_char_" + std::to_string(i)] = text[i];
  measure_paint_label(b);
  return std::make_unique<AhemBox>(b, style_for(b));
}

inline void replace_contents(const Request& r, cgpui::GridElement& grid) {
  using namespace cgpui;
  std::vector<GridContent> before;
  const bool svg = r.underlying == "remove-svg";
  if (r.boxes.size() != (svg ? 3 : 2) || r.to.empty() || r.to.find_first_not_of(" \t\r\n") != std::string::npos)
    throw std::runtime_error("invalid replace-contents tree");
  // Script elements are display:none, so only collapsible text and the
  // optional SVG produce box-tree input for the first offsetTop read.
  if (svg) {
    const auto& b = r.boxes[1];
    const auto start = b.get("space_before");
    const float h = b.get("svg_height");
    if (!(start > 0 && start < r.to.size() && std::floor(start) == start) ||
        !(h > 0 && h < 600) || !b.css.starts_with("<svg ") || !b.css.ends_with("</polygon></svg>"))
      throw std::runtime_error("missing inline SVG polygon");
    const ImageIntrinsicSize natural{.height=h};
    auto src = checked(svg_image_source({1}, natural.object_size(), b.css).with_intrinsic_size(natural));
    before.emplace_back(r.to.substr(0, static_cast<std::size_t>(start)));
    before.emplace_back(std::make_unique<ImageElement>(ImageElementKind::svg, std::move(src), StyleState{}));
    before.emplace_back(r.to.substr(static_cast<std::size_t>(start)));
  } else before.emplace_back(r.to);
  auto& items = grid.children();
  items = checked(make_grid_items(std::move(before), anonymous_run));
  (void)grid.layout_grid({});
  if (items.size() != static_cast<std::size_t>(svg)) throw std::runtime_error("unexpected initial Grid items");
  if (!svg) return;
  PaintList list;
  grid.paint(list);
  const auto& image = dynamic_cast<const ImageElement&>(*items.front());
  if (!image.layout_bounds() || image.layout_bounds()->size.height != r.boxes[1].get("svg_height") ||
      image.source().svg_source() != r.boxes[1].css || list.commands().empty() ||
      list.commands().back().kind != PaintCommandKind::image)
    throw std::runtime_error("missing SVG before removal");
  items.erase(items.begin());
  if (grid.layout_grid({}).box.size.height != 0)
    throw std::runtime_error("stale SVG after offsetTop flush");
}

inline std::string item_text(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2 || !r.boxes.back().get("paint_label"))
    throw std::runtime_error("expected anonymous item program");
  const auto style = style_for(r.boxes.front());
  const auto last = PaintLabel(r.boxes.back()).text;
  if (r.underlying == "block") {
    if (r.boxes.size() != 2 || !r.css.empty()) throw std::runtime_error("unexpected reference block");
    StyledElement block(style, anonymous_run(last));
    LayoutInput input;
    // A normal block fills the available inline size; the text does not.
    input.constraints.min_size.width = input.constraints.max_size.width = style.preferred_size.width;
    (void)block.layout(input);
    PaintList list;
    block.paint(list);
    return paint_commands(list, {});
  }
  GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style});
  if (r.underlying == "static-span" || r.underlying == "reveal-span")
    return separate_text(r, grid, anonymous_run);
  auto& items = grid.children();
  std::vector<GridContent> text;
  if (r.underlying == "merge") {
    if (r.boxes.size() != 4 || !r.boxes[2].get("remove_span"))
      throw std::runtime_error("missing intervening span");
    const auto first = PaintLabel(r.boxes[1]).text;
    std::vector<GridContent> before;
    before.emplace_back(first);
    before.emplace_back(std::make_unique<StyledElement>(Style{}));
    before.emplace_back(last);
    items = checked(make_grid_items(std::move(before), anonymous_run));
    (void)grid.layout_grid({});
    if (items.size() != 3 || !items[1]->layout_bounds()) throw std::runtime_error("span not laid out");
    items.erase(items.begin()+1);
    // Rebuild from the original adjacent text nodes, not the already
    // collapsed anonymous labels whose trailing space was trimmed.
    text.emplace_back(first);
  } else if (r.underlying == "remove-svg" || r.underlying == "replace-script") {
    replace_contents(r, grid);
  } else if ((r.underlying != "grid" && r.underlying != "raw") || r.boxes.size() != 2) {
    throw std::runtime_error("unexpected anonymous item mutation");
  }
  text.emplace_back(r.underlying == "raw" ? r.to : last);
  items = checked(make_grid_items(std::move(text), anonymous_run));
  const auto state = grid.layout_grid({});
  if (items.size() != 1 || state.rows.sizes.size() != 1 || !items.front()->layout_bounds())
    throw std::runtime_error("anonymous text did not form one Grid item");
  return paint(grid);
}

} // namespace grid_wpt
