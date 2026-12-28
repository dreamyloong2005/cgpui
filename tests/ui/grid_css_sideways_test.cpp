#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void writing_keywords() {
  for (const bool rl : {false, true}) {
    const auto mode = rl ? GridWritingMode::sideways_rl : GridWritingMode::sideways_lr;
    const auto name = rl ? "sideways-rl" : "sideways-lr";
    const std::string css = rl ? "writing-mode:SIDEWAYS-RL" : "writing-mode:Sideways-Lr";
    const auto g = parse_grid_template(css).value();
    const auto p = parse_grid_placement(css).value();
    if (g.writing_mode != mode || p.writing_mode != mode ||
        grid_css_value(css, "writing-mode").value() != name ||
        grid_css_value(css, "writing-mode", {}, true).value() != name ||
        parse_grid_template(serialize_grid_css(g)).value().writing_mode != mode ||
        parse_grid_placement(serialize_grid_css(p)).value().writing_mode != mode)
      throw std::runtime_error("sideways writing-mode did not round-trip");
  }
  for (auto bad : {"writing-mode:sideways", "writing-mode:sideways-rl rtl",
                   "writing-mode:'sideways-lr'", "writing-mode:sideways-lr()"})
    if (parse_grid_template(bad) || parse_grid_placement(bad) || grid_css_value(bad, "writing-mode"))
      throw std::runtime_error("invalid sideways keyword accepted");
}

void logical_mapping() {
  // A sideways line behaves like a rotated horizontal line even when
  // text-orientation:upright is inherited from a vertical ancestor.
  for (const bool rtl : {false, true}) {
    for (const bool rl : {false, true}) {
      const auto css = std::string("margin-inline:3px auto;padding-block:4px 5px;"
          "inset-inline:6px 7px;inline-size:12px;min-block-size:8px;writing-mode:") +
          (rl ? "sideways-rl" : "sideways-lr") + "!important;writing-mode:horizontal-tb;"
          "direction:" + (rtl ? "rtl" : "ltr");
      const GridCssContext context{.inherited_text_orientation=GridTextOrientation::upright};
      const auto p = parse_grid_placement(css, context).value();
      const bool bottom = rl == rtl;
      if ((bottom ? p.margin.bottom : p.margin.top).value().pixels != 3 ||
          !(bottom ? p.auto_margins.top : p.auto_margins.bottom) ||
          (rl ? p.padding.right : p.padding.left).value().pixels != 4 ||
          p.inset.top.value().pixels != (bottom ? 7 : 6) || p.limits.height.value().pixels != 12 ||
          grid_css_value(css, "min-width", context, true).value() != "8px" ||
          grid_css_value(css, "margin-top", context, true).value() != (bottom ? "auto" : "3px") ||
          grid_css_value(css, "padding-right", context, true).value() != (rl ? "4px" : "5px") ||
          grid_css_value(css, "bottom", context, true).value() != (bottom ? "6px" : "7px"))
        throw std::runtime_error("sideways logical and physical sides diverged");
    }
  }
}

void inherited_mode() {
  const GridCssRule path[] = {
      {"writing-mode:sideways-lr;text-orientation:upright;margin-bottom:7px"},
      {"margin-inline-start:inherit;inset-block-end:5px;writing-mode:unset"},
      {"writing-mode:sideways-rl;direction:rtl;margin-inline-start:inherit;inset-block-end:inherit"},
      {"writing-mode:initial;margin-inline-start:inherit"}};
  const auto child = std::span(path).first(2);
  const auto grandchild = std::span(path).first(3);
  if (grid_computed_value(child, "writing-mode").value() != "sideways-lr" ||
      grid_computed_value(child, "margin-bottom").value() != "7px" ||
      grid_computed_value(child, "right").value() != "5px" ||
      grid_computed_value(grandchild, "margin-bottom").value() != "7px" ||
      grid_computed_value(grandchild, "left").value() != "5px" ||
      grid_computed_value(path, "margin-right").value() != "7px")
    throw std::runtime_error("inherited sideways logical values used the wrong writing context");
}
} // namespace

int main() {
  try {
    writing_keywords();
    logical_mapping();
    inherited_mode();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
