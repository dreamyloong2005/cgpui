#pragma once

#include "grid_wpt_image_change.hpp"
#include "grid_wpt_image_clip.hpp"
#include "grid_wpt_style.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace grid_wpt {

inline std::string vector_commands(const cgpui::PaintList& list, const cgpui::ImageAssetDescriptor& asset);

// Report the untranslated native SVG command and all preceding fills.
// The independent reference supplies a viewport and the same vector
// drawing, not an approximation with the bounding rectangle's color.
inline std::string vector_image(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 2 || !r.to.starts_with("<svg ") || !r.to.ends_with("</svg>"))
    throw std::runtime_error("expected one inline SVG asset");
  const auto& panel = r.boxes.front();
  const auto& b = r.boxes.back();
  const Size size{panel.get("width"), panel.get("height")};
  if (!(size.width > 0 && size.height > 0 && size.width <= 800 && size.height <= 600))
    throw std::runtime_error("invalid vector panel");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(panel)});
  ImageIntrinsicSize metrics;
  if (b.values.contains("natural_width")) metrics.width = b.get("natural_width");
  if (b.values.contains("natural_height")) metrics.height = b.get("natural_height");
  if (b.values.contains("view_width") || b.values.contains("view_height"))
    metrics.ratio = Size{b.get("view_width"), b.get("view_height")};
  // The renderer allocation must remain positive even if either natural
  // extent is zero. It is not a sizing input to the Grid.
  auto source = checked(svg_image_source({1}, size, r.to).with_intrinsic_size(metrics));
  const auto asset = source.asset();
  auto node = std::make_unique<ImageElement>(ImageElementKind::image, std::move(source),
                                             StyleState{.base=style_for(b)});
  auto& image = *node;
  configure(image, b, checked(parse_grid_placement(b.css, r.context)));
  root.children().push_back(std::move(node));
  flush_pending_image(root, {});
  (void)root.layout_grid({});
  PaintList list;
  root.paint(list);
  if (image.source().svg_source() != r.to || list.commands().size() < 2 ||
      list.commands().back().kind != PaintCommandKind::image)
    throw std::runtime_error("missing source, panel or vector paint");
  return vector_commands(list, asset);
}

inline std::string vector_commands(const cgpui::PaintList& list, const cgpui::ImageAssetDescriptor& asset) {
  using namespace cgpui;
  std::ostringstream out;
  out << std::setprecision(9);
  for (const auto& cmd : list.commands()) {
    const auto& stack = cmd.clip_stack;
    if (cmd.clip_rect || stack.full_depth) {
      if ((cmd.kind != PaintCommandKind::image && cmd.kind != PaintCommandKind::solid_rect) ||
          !cmd.clip_rect || !stack.current_clip_rect || stack.truncated || stack.full_depth != 1 ||
          stack.clips.size() != 1)
        throw std::runtime_error("unsupported vector clip stack");
      const auto box = cmd.kind == PaintCommandKind::image ? cmd.image.bounds : cmd.solid_rect.rect;
      if (!contained_image(box, *cmd.clip_rect) || !contained_image(box, *stack.current_clip_rect) ||
          !contained_image(box, stack.clips.front()))
        throw std::runtime_error("vector viewport or fill exceeds active clip");
    }
    if (cmd.composition_stack.truncated || cmd.metadata != PaintMetadata{})
      throw std::runtime_error("clipped or transformed vector paint");
    for (const auto& m : cmd.composition_stack.entries)
      if (m != PaintMetadata{}) throw std::runtime_error("composited vector command");
    if (cmd.kind == PaintCommandKind::image && &cmd == &list.commands().back()) {
      const auto& sample = cmd.image;
      const auto& a = sample.asset;
      if (a.id != asset.id || a.pixel_width != asset.pixel_width || a.pixel_height != asset.pixel_height ||
          a.logical_size.width != asset.logical_size.width || a.logical_size.height != asset.logical_size.height ||
          a.format != asset.format || a.stride != asset.stride || a.byte_size != asset.byte_size ||
          sample.sampling != ImageSamplingMode::linear || sample.tint || sample.source_rect)
        throw std::runtime_error("modified SVG asset");
      const auto [p, s] = sample.bounds;
      out << "I " << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height;
    } else if (cmd.kind == PaintCommandKind::solid_rect) {
      const auto& fill = cmd.solid_rect;
      const auto [p, s] = fill.rect;
      if (fill.color.a != 1 || !(s.width >= 0 && s.height >= 0))
        throw std::runtime_error("invalid panel background");
      if (!s.width || !s.height) continue;
      out << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' '
          << std::lround(fill.color.r*255) << ' ' << std::lround(fill.color.g*255) << ' '
          << std::lround(fill.color.b*255) << ' ';
    } else throw std::runtime_error("unexpected vector panel paint");
  }
  return out.str();
}

} // namespace grid_wpt
