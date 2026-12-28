#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// A fully transparent, undecorated image still contributes its ratio to
// the Grid. Validate both commands, including image opacity and bounds.
inline std::string image_alpha(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 2 || r.boxes.back().get("opacity", -1) != 0)
    throw std::runtime_error("expected one zero-opacity image");
  const auto& b = r.boxes.front();
  const auto& item = r.boxes.back();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  Images images;
  auto child = images.make(item, style_for(item).with_opacity(item.get("opacity")), true);
  configure(*child, item, checked(parse_grid_placement(item.css, r.context)));
  root.children().push_back(std::move(child));
  LayoutInput input;
  input.constraints.max_size.width = b.get("available_width");
  (void)root.layout_grid(input);
  PaintList list;
  root.paint(list);
  const auto commands = list.commands();
  if (commands.size() != 2 || commands[0].kind != PaintCommandKind::solid_rect ||
      commands[1].kind != PaintCommandKind::image || !images.color(commands[1].image))
    throw std::runtime_error("missing Grid or image paint");
  PaintMetadata transparent{.opacity=0};
  for (std::size_t i = 0; i < commands.size(); ++i) {
    const auto& cmd = commands[i];
    const auto expected = i ? transparent : PaintMetadata{};
    if (cmd.metadata != expected || cmd.clip_rect || cmd.clip_stack.full_depth ||
        cmd.composition_stack.truncated || cmd.composition_stack.current_metadata != expected)
      throw std::runtime_error("unexpected image transparency or clipping");
    for (const auto& m : cmd.composition_stack.entries)
      if (m != PaintMetadata{} && m != expected)
        throw std::runtime_error("unexpected image compositing");
  }
  const auto& fill = commands.front().solid_rect;
  const auto [origin, size] = commands[1].image.bounds;
  if (!(size.width > 0 && size.height > 0) || origin.x != fill.rect.origin.x || origin.y != fill.rect.origin.y ||
      size.width != fill.rect.size.width || size.height != fill.rect.size.height)
    throw std::runtime_error("transparent image does not fill its Grid");
  PaintList visible;
  visible.fill_rect(fill.rect, fill.color);
  return paint_commands(visible, images);
}

} // namespace grid_wpt
