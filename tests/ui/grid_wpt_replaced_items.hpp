#pragma once

#include "grid_wpt_image_margin.hpp"
#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// viewBox supplies a ratio; authored dimensions provide optional
// independent intrinsic lengths. The SVG is empty: its CSS
// background, rather than an approximation of its viewport, is the ink.
inline std::string empty_svg_item(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  const auto& leaf = r.boxes.back();
  const Size ratio{leaf.get("view_width"), leaf.get("view_height")};
  if (r.kind != "reftest" || r.boxes.size() != 2 || !(ratio.width > 0 && ratio.height > 0) ||
      !r.to.starts_with("<svg ") || !r.to.ends_with("\"></svg>") || r.to.find('>') != r.to.size()-7)
    throw std::runtime_error("expected a single empty viewBox SVG");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(frame)});
  configure(root, frame, {});
  ImageIntrinsicSize metrics{.ratio=ratio};
  if (leaf.values.contains("natural_width")) metrics.width = leaf.get("natural_width");
  if (leaf.values.contains("natural_height")) metrics.height = leaf.get("natural_height");
  auto src = checked(svg_image_source({1}, ratio, r.to).with_intrinsic_size(metrics));
  const auto asset = src.asset();
  auto node = std::make_unique<ImageElement>(ImageElementKind::image, std::move(src),
                                             StyleState{.base=style_for(leaf)});
  auto& image = *node;
  configure(image, leaf, checked(parse_grid_placement(leaf.css, r.context)));
  root.children().push_back(std::move(node));
  (void)root.layout_grid({});
  PaintList list;
  root.paint(list);
  const auto commands = list.commands();
  if (image.source().svg_source() != r.to || commands.size() != 2 ||
      commands.front().kind != PaintCommandKind::solid_rect || commands.back().kind != PaintCommandKind::image)
    throw std::runtime_error("missing SVG or its background");
  const auto [p, s] = commands.front().solid_rect.rect;
  const auto [q, t] = commands.back().image.bounds;
  if (p.x != q.x || p.y != q.y || s.width != t.width || s.height != t.height ||
      !(s.width > 0 && s.height > 0))
    throw std::runtime_error("SVG viewport and fill differ");
  const auto stream = vector_commands(list, asset);
  return stream.substr(0, stream.find(" I "));
}

// Keep both block wrappers alive. The second item's descendant, when
// present, contributes through normal block layout, not a fixed track.
inline std::string canvas_item(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || (r.boxes.size() != 3 && r.boxes.size() != 5) ||
      !r.boxes[2].get("image_canvas") || !(r.boxes[2].get("height_percent") > 0))
    throw std::runtime_error("expected a percentage-sized canvas");
  const auto& frame = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(frame)});
  configure(root, frame, {});
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& host = r.boxes[i++];
    auto child = build_item(r, i, images);
    AnyElement node;
    if (host.get("inline_canvas"))
      node = std::make_unique<InlineImageBlock>(style_for(host), std::move(child));
    else
      node = std::make_unique<StyledElement>(style_for(host), std::move(child));
    configure(*node, host, checked(parse_grid_placement(host.css, r.context)));
    root.children().push_back(std::move(node));
  }
  LayoutInput input;
  auto& space = input.constraints.max_size.width;
  space = frame.get("available_width", space);
  (void)root.layout_grid(input);
  if (frame.get("body_strut")) align_inline_grid(root);
  return paint(root, images);
}
} // namespace grid_wpt
