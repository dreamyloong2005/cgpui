#pragma once

#include "cgpui/ui/grid_content.hpp"
#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// No wrappers are sent for direct text. Let CGPUI decide which character
// sequences actually create anonymous items, including whitespace-only runs.
inline cgpui::AnyElement content_word(std::string word, const Box& font) {
  const auto em = font.get("space_width");
  if (em <= 0 || !font.values.contains("glyph_r") || word.empty() ||
      word.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")
          != std::string::npos)
    throw std::runtime_error("unsupported anonymous Ahem run");
  Box b;
  b.values = {{"space_width", em}, {"line_height", em}, {"word_0", em * word.size()},
              {"min_content", em * word.size()}, {"max_content", em * word.size()},
              {"glyph_r", font.get("glyph_r")}, {"glyph_g", font.get("glyph_g")},
              {"glyph_b", font.get("glyph_b")}};
  return std::make_unique<AhemBox>(b, cgpui::Style{});
}

inline std::string content_flow(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 3) throw std::runtime_error("missing grid siblings");
  const auto width = r.boxes[0].get("width");
  const bool line = r.boxes[0].get("inline_line");
  GridElement host(GridTemplate::css());
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& frame = r.boxes.at(i++);
    auto t = checked(parse_grid_template(frame.tracks, r.context));
    if (line != (t.inline_sizing == GridSizing::inline_grid))
      throw std::runtime_error("unexpected outer display type");
    std::vector<GridContent> content;
    for (int k = 0; k < frame.get("child_count"); ++k) {
      const auto& part = r.boxes.at(i++);
      if (part.get("direct_text")) content.emplace_back(part.css);
      else {
        if (!part.values.contains("glyph_r")) throw std::runtime_error("missing Ahem word");
        content.emplace_back(std::make_unique<AhemBox>(part, style_for(part)));
      }
    }
    auto items = checked(make_grid_items(std::move(content), [&](auto word) {
      return content_word(std::move(word), frame);
    }));
    host.children().push_back(std::make_unique<GridElement>(
        std::move(t), StyleState{.base=style_for(frame)}, std::move(items)));
  }
  if (line) {
    // The extractor requires adjacent tags: no intervening space advance.
    layout_ahem_line(host, 0, width);
    for (const auto& child : host.children()) {
      const auto& grid = static_cast<const GridElement&>(*child);
      const float base = grid.block_baseline().value_or(grid.layout_bounds()->size.height);
      if (base < 16) throw std::runtime_error("unknown parent line strut");
    }
  } else {
    float y = 0;
    for (const auto& child : host.children()) {
      const auto size = child->layout({}).size;
      child->place_layout({{0, y}, size});
      y += size.height;
    }
    host.set_layout_bounds({.size={width, y}});
  }
  return paint(host);
}

} // namespace grid_wpt
