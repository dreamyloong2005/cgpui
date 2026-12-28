#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_scroll_nodes.hpp"

#include <cmath>

namespace grid_wpt {

// Forced classic gutters for the horizontal, LTR Grid model fixtures.
// A definite-size CSS box reserves its scrollbars inside the specified
// dimensions. Intrinsic boxes instead include them as non-content edges.
// These are size probes only, not a DOM scrollbar or painting backend.
inline void apply_scroll_frame(const Box& box, cgpui::Style& style) {
  const auto dx = box.values.at("gutter_width"), dy = box.values.at("gutter_height");
  const auto reserve = [](float& size, float& padding, float gutter, bool fixed) {
    if (!(gutter >= 0 && std::isfinite(gutter)) || (fixed && !(size > gutter)))
      throw std::runtime_error("invalid forced scrollbar extent");
    if (fixed) size -= gutter;
    padding += gutter;
  };
  reserve(style.preferred_size.width, style.padding.right, dx, box.values.contains("width"));
  reserve(style.preferred_size.height, style.padding.bottom, dy, box.values.contains("height"));
  style.overflow = cgpui::Overflow::hidden;
}

// The independent #measure element has no border or authored padding.
// Expose its offset and client sizes separately, not any expected delta.
inline std::string measure_scroll_frame(const Box& b, const cgpui::GridElement& grid) {
  using namespace cgpui;
  std::ostringstream out;
  if (b.get("read_client_width")) {
    if (grid.style().padding.left || b.get("padding_right"))
      throw std::runtime_error("expected an unpadded grid client");
    const auto width = grid.layout_bounds().value().size.width;
    ScrollState state;
    state.set_viewport_size({width - grid.style().padding.right, 0});
    out << std::lround(state.viewport_size().width);
  } else {
    const auto width = b.values.at("measure_width");
    Style frame;
    frame.padding.right = b.values.at("measure_gutter_width");
    frame.padding.bottom = b.values.at("measure_gutter_height");
    Style content;
    content.min_size = {width - frame.padding.right, b.values.at("measure_min_height")};
    if (!(content.min_size.width > 0 && content.min_size.height > 0) ||
        frame.padding.right < 0 || frame.padding.bottom < 0)
      throw std::runtime_error("invalid scroll calibration frame");
    ScrollState state;
    StyledElement reference(frame, std::make_unique<ScrollElement>(
        state, std::make_unique<StyledElement>(content)));
    LayoutInput input;
    input.constraints.min_size.width = input.constraints.max_size.width = width;
    const auto outer = reference.layout(input).size;
    const auto client = state.viewport_size();
    if (!(client.width > 0 && client.height > 0)) throw std::runtime_error("empty calibration viewport");
    out << std::lround(outer.width) << ' ' << std::lround(outer.height) << ' '
        << std::lround(client.width) << ' ' << std::lround(client.height);
  }
  return out.str() + ";";
}

} // namespace grid_wpt
