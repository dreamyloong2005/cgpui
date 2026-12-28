#pragma once

#include "grid_wpt_first_text.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace grid_wpt {

inline std::string button_first_letter(const Request& r) {
  using namespace cgpui;
  const auto& button = r.boxes.front();
  const auto nested = button.get("nested");
  if (r.boxes.size() < 3 || r.boxes.size() > 40 || r.underlying.empty() || r.to.empty())
    throw std::runtime_error("invalid button text");
  auto tracks = checked(parse_grid_template(r.css, r.context));
  if (tracks.inline_sizing != GridSizing::automatic) throw std::runtime_error("expected Grid button");
  tracks.inline_sizing = GridSizing::fit_content; // HTML button's auto width.
  GridElement grid(std::move(tracks), {.base=style_for(button)});
  const auto paragraph = [&](const std::string& text) -> AnyElement {
    std::string joined;
    for (std::size_t i = 1; i < r.boxes.size(); ++i) {
      if (r.boxes[i].get("space")) joined += ' ';
      joined += PaintLabel(r.boxes[i]).text;
    }
    if (text != joined) throw std::runtime_error("button text did not survive box generation");
    // The outer span is a Grid item, the inner span part of its single
    // inline formatting context. The control is instead anonymous text.
    const GridTextScope path[]{ink_scope(button, "grid", true), ink_scope(button, "span")};
    const auto ink = grid_text_first_colors(box_color(button, "ink_"), std::span(path, nested ? 2u : 1u));
    auto content = r;
    content.boxes.front() = {};
    return std::make_unique<ParagraphBox>(content, ink, FontDescriptor{.family="Arial"}, r.context.em, true);
  };
  std::vector<GridContent> children;
  if (nested) {
    auto at = button.get("span_offset");
    if (!(at > 0 && at < r.underlying.size() && std::floor(at) == at))
      throw std::runtime_error("missing span offset");
    children.emplace_back(r.underlying.substr(0, static_cast<std::size_t>(at)));
    children.emplace_back(paragraph(grid_anonymous_text(r.to)));
    children.emplace_back(r.underlying.substr(static_cast<std::size_t>(at)));
  } else {
    children.emplace_back(r.underlying);
  }
  grid.children() = checked(make_grid_items(std::move(children), paragraph));
  if (grid.children().size() != 1) throw std::runtime_error("unexpected button items");
  const auto box = grid.layout_grid({.constraints={.max_size={784, 584}}}).box;
  std::ostringstream result;
  result << std::setprecision(9) << box.size.width << ' ' << box.size.height << '|' << paint(grid);
  return result.str();
}

} // namespace grid_wpt
