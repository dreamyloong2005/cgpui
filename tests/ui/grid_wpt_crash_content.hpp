#pragma once

#include "grid_wpt_bounds.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace grid_wpt {

// Keep raw text until anonymous item generation, including the normally
// invisible style and script text in the universal-selector documents.
inline std::string crash_content(const Request& r, cgpui::GridElement& root) {
  using namespace cgpui;
  std::size_t index = 1;
  const auto read = [&](auto&& self, int count, int depth) -> std::vector<AnyElement> {
    if (depth > 5 || count < 0 || count > 8) throw std::runtime_error("invalid crash subtree");
    std::vector<GridContent> content;
    for (int i = 0; i < count; ++i) {
      const auto& b = r.boxes.at(index++);
      if (b.get("direct_text")) content.emplace_back(b.css);
      else if (b.get("block_text")) {
        auto label = std::make_unique<LabelElement>(b.css, Style{}.with_font_size(16));
        content.emplace_back(std::make_unique<StyledElement>(Style{}, std::move(label)));
      } else {
        auto grid = std::make_unique<GridElement>(checked(parse_grid_template(b.tracks, r.context)),
            StyleState{.base=style_for(b)}, self(self, static_cast<int>(b.get("child_count", -1)), depth+1));
        configure(*grid, b, {});
        content.emplace_back(std::move(grid));
      }
    }
    return checked(make_grid_items(std::move(content), [](std::string value) {
      return std::make_unique<LabelElement>(std::move(value), Style{}.with_font_size(16));
    }));
  };
  LayoutInput input;
  input.constraints.max_size.width = r.boxes.front().get("available_width");
  auto& children = root.children();
  const auto& op = r.underlying;
  const bool universal = op == "append-root" || op == "append-head";
  children = read(read, universal ? 2 : 1, 0);
  if (children.size() != (universal ? 2 : 1)) throw std::runtime_error("missing initial items");
  if (universal) {
    auto* parent = &root;
    if (op == "append-head") {
      (void)root.layout_grid(input); // load, then insert a style element
      parent = &dynamic_cast<GridElement&>(*children.front());
    }
    auto extra = read(read, 1, 0);
    parent->children().push_back(std::move(extra.at(0)));
  } else if (op == "append-embed") {
    (void)root.layout_grid(input);
    if (!dynamic_cast<LabelElement*>(children.front().get()) || !children.front()->layout_bounds())
      throw std::runtime_error("missing initial anonymous item");
    const auto& b = r.boxes.at(index++);
    if (!b.get("absolute") || !b.get("viewport_cb")) throw std::runtime_error("expected positioned embed");
    // No src: replaced box with neither intrinsic dimensions nor a ratio.
    auto image = std::make_unique<ImageElement>(ImageElementKind::image,
        checked(ImageSource{}.with_intrinsic_size({})), StyleState{.base=style_for(b)});
    configure(*image, b, {});
    children.push_back(std::move(image));
  } else if (op == "paint") {
    const auto before = root.layout_grid(input);
    auto& change = dynamic_cast<GridElement&>(*children.front());
    auto& nested = dynamic_cast<GridElement&>(*change.children().at(1));
    auto& x = dynamic_cast<StyledElement&>(*nested.children().at(0));
    if (before.subgrids.size() != 1 || before.subgrids[0].subgrids.size() != 1 ||
        !x.layout_bounds() || !x.child() || !x.child()->layout_bounds() || r.to != "contain:paint")
      throw std::runtime_error("incomplete initial subgrid chain");
    // As in boxes.dimensions, a non-Grid border must also contribute
    // to layout insets. The native StyledElement border is paint-only.
    x.set_inline_style({.border_color=rgb(255, 0, 0), .border_width=EdgeSizes{1, 1, 1, 1}});
    x.set_grid_placement(checked(parse_grid_placement("padding:1px", r.context)));
    change.set_grid_template(checked(parse_grid_template(r.boxes[1].tracks + ";" + r.to, r.context)));
  } else if (op != "strict") throw std::runtime_error("unknown Grid content mutation");
  if (index != r.boxes.size()) throw std::runtime_error("unused crash input");
  const auto after = root.layout_grid(input);
  if ((op == "paint" && !after.subgrids.empty()) ||
      (op == "strict" && (after.subgrids.size() != 1 || !after.subgrids[0].rows.subgrid ||
                          !after.subgrids[0].columns.subgrid)))
    throw std::runtime_error("unexpected containment boundary");
  return measured_bounds(root);
}

} // namespace grid_wpt
