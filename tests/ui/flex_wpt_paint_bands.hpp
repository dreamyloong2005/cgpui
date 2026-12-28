#pragma once

#include "flex_wpt_paint_box.hpp"
#include "flex_wpt_paint_stops.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

namespace flex_wpt {

// Test-host brush, not a CSS gradient implementation in CGPUI. Expand only the
// unique native fill with this node's bounds and first authored stop. Copying
// its command retains paint order, clip stack and composition for every band.
inline std::vector<cgpui::PaintCommand> band_draws(
    std::istream& in, const std::vector<cgpui::Element*>& nodes,
    std::span<const cgpui::PaintCommand> commands) {
  using namespace cgpui;
  std::string tag, axis;
  std::size_t index, count;
  bool repeat;
  if (!(in >> tag >> index >> axis >> repeat >> count) || tag != "bands" || index >= nodes.size() ||
      !nodes[index] || !count || count > 128)
    throw std::runtime_error("invalid gradient brush");
  const auto bands = read_paint_bands(in, axis, repeat, count);
  const int period = bands.back().to;
  const auto frame = nodes[index]->layout_bounds().value();
  const bool horizontal = axis == "right";
  bool found = false;
  std::vector<PaintCommand> output;
  for (const auto& cmd : commands) {
    const auto r = cmd.solid_rect.rect;
    if (cmd.kind != PaintCommandKind::solid_rect || box_rgb(cmd.solid_rect.color) != bands.front().rgb ||
        r.origin.x != frame.origin.x || r.origin.y != frame.origin.y ||
        r.size.width != frame.size.width || r.size.height != frame.size.height) {
      output.push_back(cmd);
      continue;
    }
    const auto extent = horizontal ? r.size.width : r.size.height;
    const float units = axis == "percent" ? 100.f : extent;
    if (found || !(extent > 0 && extent <= 2048) || (!repeat && period < units) ||
        (axis == "transitions" && period != extent) ||
        (index == 0 && cmd.clip_rect))
      throw std::runtime_error("ambiguous or incomplete band draw");
    found = true;
    const auto position = [&](int v) {
      return axis == "percent" ? v * extent / 100.f : static_cast<float>(v);
    };
    for (int base = 0; base < units; base += period) {
      for (const auto& b : bands) {
        const float start = position(base + b.from);
        if (start >= extent) break;
        const float length = std::min(extent, position(base + b.to)) - start;
        auto& fill = output.emplace_back(cmd).solid_rect;
        fill.color = Color{(b.rgb >> 16) / 255.f, ((b.rgb >> 8) & 255) / 255.f, (b.rgb & 255) / 255.f, 1.f};
        if (horizontal) {
          fill.rect.origin.x += start;
          fill.rect.size.width = length;
        } else {
          fill.rect.origin.y += start;
          fill.rect.size.height = length;
        }
      }
    }
  }
  if (!found) throw std::runtime_error("missing gradient fill");
  return output;
}

} // namespace flex_wpt
