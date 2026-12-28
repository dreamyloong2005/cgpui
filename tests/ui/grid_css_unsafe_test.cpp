#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void parsed_positions() {
  for (auto position : {"start", "center", "end", "flex-start", "flex-end", "flow-start", "flow-end"}) {
    const auto value = std::string("unsafe ") + position;
    const auto grid = parse_grid_template("place-items:" + value + ";place-content:" + value).value();
    const auto item = parse_grid_placement("place-self:" + value).value();
    const auto g = parse_grid_template(serialize_grid_css(grid)).value();
    const auto p = parse_grid_placement(serialize_grid_css(item)).value();
    if (!g.unsafe_align_items || !g.unsafe_justify_items || !g.unsafe_align_content ||
        !g.unsafe_justify_content || !p.unsafe_align_self || !p.unsafe_justify_self ||
        g.align_items != grid.align_items || g.justify_items != grid.justify_items ||
        g.align_content != grid.align_content || g.justify_content != grid.justify_content ||
        p.align_self != item.align_self || p.justify_self != item.justify_self)
      throw std::runtime_error("single-value unsafe shorthand lost its second axis or position");
  }
  const auto g = parse_grid_template("place-content:safe center unsafe left;"
                                     "place-items:unsafe self-end unsafe right").value();
  const auto p = parse_grid_placement("place-self:unsafe self-start safe self-end").value();
  if (g.unsafe_align_content || !g.unsafe_justify_content || !p.unsafe_align_self || p.unsafe_justify_self ||
      grid_css_value(serialize_grid_css(g), "place-content").value() != "safe center unsafe left" ||
      grid_css_value(serialize_grid_css(g), "place-items").value() != "unsafe self-end unsafe right" ||
      grid_css_value(serialize_grid_css(p), "place-self").value() != "unsafe self-start safe self-end")
    throw std::runtime_error("safe and unsafe positions were conflated");
}

void cascade() {
  const auto g = parse_grid_template("place-items:unsafe center;align-items:center;"
      "place-content:unsafe end;place-content:last baseline;justify-items:unsafe left!important;"
      "justify-items:safe end").value();
  const auto p = parse_grid_placement("align-self:unsafe end!important;"
      "place-self:unsafe start;justify-self:initial").value();
  if (g.unsafe_align_items || !g.unsafe_justify_items || g.justify_items != GridAlign::left ||
      g.unsafe_align_content || g.unsafe_justify_content || g.justify_content != GridDistribution::start ||
      !p.unsafe_align_self || p.align_self != GridAlign::end || p.unsafe_justify_self ||
      p.justify_self != GridAlign::automatic)
    throw std::runtime_error("overridden overflow preference leaked through the cascade");
  auto changed = parse_grid_placement("place-self:unsafe end").value();
  changed.align_self = GridAlign::baseline;
  changed.justify_self = GridAlign::safe_center;
  if (grid_css_value(serialize_grid_css(changed), "place-self").value() != "baseline safe center")
    throw std::runtime_error("typed edits produced invalid overflow combinations");
}

void declarations() {
  for (auto name : {"place-self", "place-content", "place-items"}) {
    const auto css = std::string(name) + ":UNSAFE center center";
    if (grid_css_text(css).value() != std::string(name) + ": unsafe center center;" ||
        grid_css_value(css, name, {}, true).value() != "unsafe center center")
      throw std::runtime_error("explicit unsafe must stay distinct from omitted overflow");
    const auto inherited = std::string(name) + ":inherit";
    const GridCssRule path[] = {{css}, {inherited}};
    if (grid_computed_value(path, name).value() != "unsafe center center")
      throw std::runtime_error("per-axis overflow preference lost during explicit inheritance");
  }
  // Box Alignment §§6.1–6.2 include normal in the optional overflow
  // group for self-alignment, unlike the items and content properties.
  const auto css = "place-self:safe normal unsafe normal";
  const auto normal = parse_grid_placement(css).value();
  if (normal.align_self != GridAlign::safe_normal || normal.unsafe_align_self ||
      normal.justify_self != GridAlign::normal || !normal.unsafe_justify_self ||
      grid_css_value(css, "place-self", {}, true).value() != "safe normal unsafe normal" ||
      grid_css_value(serialize_grid_css(normal), "place-self").value() != "safe normal unsafe normal")
    throw std::runtime_error("overflow preferences missing from normal self alignment");
  for (auto bad : {"align-items:unsafe normal", "place-items:safe normal", "place-content:safe normal",
                   "place-content:unsafe space-between",
                   "place-items:unsafe safe center", "align-content:unsafe left",
                   "justify-items:unsafe baseline", "place-content:unsafe stretch"})
    if (parse_grid_template(bad) || grid_css_text(bad))
      throw std::runtime_error("invalid unsafe container value accepted");
  for (auto bad : {"align-self:unsafe auto", "place-self:unsafe", "justify-self:unsafe last baseline"})
    if (parse_grid_placement(bad) || grid_css_text(bad))
      throw std::runtime_error("invalid unsafe self value accepted");
}
} // namespace

int main() {
  try {
    parsed_positions();
    cascade();
    declarations();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
