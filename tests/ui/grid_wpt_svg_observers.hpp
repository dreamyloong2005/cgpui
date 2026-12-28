#pragma once

#include "grid_wpt_image_margin.hpp"
#include "grid_wpt_svg_resources.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

namespace grid_wpt {

// Notify from the observed block's real Grid layout passes, not by
// manually walking the resource links after a successful layout.
class ObservedSvgBlock final : public InlineImageBlock {
 public:
  explicit ObservedSvgBlock(SvgResources& resources)
      : InlineImageBlock(cgpui::Style{}, resources.image(resources.embedded)), resources_(resources) {}

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto output = InlineImageBlock::layout(input);
    if (!resources_.graph.invalidate(resources_.item))
      throw std::runtime_error("missing SVG resource observer");
    return output;
  }

 private:
  SvgResources& resources_;
};

inline std::string crash_svg_observers(const Request& r) {
  using namespace cgpui;
  if (r.kind != "crash" || r.boxes.empty() || r.boxes.front().get("frames") != 2 ||
      r.to.empty() || r.underlying.empty())
    throw std::runtime_error("incomplete SVG observer mutation");
  SvgResources resources(r);
  InlineImageBlock drawing(Style{}, resources.image(resources.drawing));
  const auto& initial = r.boxes[resources.sibling].tracks;
  TextModel data(initial);
  GridElement root(checked(parse_grid_template(r.css, r.context)));
  auto sibling = std::make_unique<TextElement>(&data, Style{}.with_font_size(16));
  const auto& text = *sibling;
  root.children().push_back(std::make_unique<ObservedSvgBlock>(resources));
  root.children().push_back(std::make_unique<StyledElement>(Style{}, std::move(sibling)));
  LayoutInput input;
  input.constraints.max_size.width = r.boxes.front().get("available_width");
  const auto origin = drawing.layout(input).size.height;
  const auto flush = [&] {
    const auto result = root.layout_grid(input);
    root.offset_layout({0, origin});
    if (result.rows.sizes.size() != 2 || !text.text_bounds() || !root.layout_bounds())
      throw std::runtime_error("missing retained Grid item layout");
  };
  const auto paint_frame = [&](bool cached) {
    PaintList list;
    drawing.paint(list);
    root.paint(list);
    const auto commands = list.commands();
    if (commands.size() < 3 || commands[0].kind != PaintCommandKind::image ||
        commands[1].kind != PaintCommandKind::image || commands[2].kind != PaintCommandKind::text ||
        commands[2].text.content != data.text() || commands[2].text.glyphs.empty())
      throw std::runtime_error("missing observer viewport or sibling paint");
    resources.raster(commands[0].image, resources.drawing, cached);
    resources.raster(commands[1].image, resources.embedded, cached);
    return commands[2].text.glyphs.size();
  };
  // Initial forced layout. Two native paint frames advance the retained
  // scene without changing it; this is not a browser animation scheduler.
  flush();
  const auto before = paint_frame(false);
  if (paint_frame(true) != before) throw std::runtime_error("unstable sibling paint");
  data.set_selection(initial.size(), initial.size());
  data.insert_text(r.to);
  flush();
  if (text.text() != initial + r.to || paint_frame(false) <= before)
    throw std::runtime_error("sibling text change did not reach the retained tree");
  return {};
}

} // namespace grid_wpt
