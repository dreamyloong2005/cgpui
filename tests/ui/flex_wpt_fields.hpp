#pragma once

#include "flex_wpt_css.hpp"
#include "flex_wpt_generated.hpp"
#include "flex_wpt_edges.hpp"
#include "flex_wpt_grid.hpp"
#include "flex_wpt_form_fields.hpp"
#include "flex_wpt_sizes.hpp"
#include "flex_wpt_table.hpp"
#include "flex_wpt_text.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <cmath>
#include <iomanip>

namespace flex_wpt {

struct Box {
  cgpui::Style style;
  cgpui::GridPlacement placement;
  cgpui::FlexItem item;
  cgpui::Size image;
  cgpui::FlexStyle css;
  GridInputs grid;
  GeneratedItems generated;
  TableFields table;
  FormFields form;
  grid_wpt::Box text;
  bool flex = false;
  bool no_box = false;
  bool measure_text = false;
  bool block_host = false;
  float inline_em = 0;
  float empty_line_height = 0;
  float editable_line = 0;
  float toggle_em = 0;
  bool radio = false;
  bool measure_baseline = false;
  bool shrink_to_fit = false;

  void set(std::string_view key, float n) {
    if (!std::isfinite(n)) throw std::runtime_error("non-finite box field");
    if (size_field(style, item, placement.limits, key, n) || table.set(key, n) || form.set(key, n) || generated.set(key, n)) return;
    if (key == "flex") flex = n != 0;
    else if (key == "image_opacity" && n == 0) style.opacity = n;
    else if ((key == "run_ink" || key == "image_background" || key == "border_ink") &&
             n >= 0 && n <= 0xffffff && n == std::floor(n)) {
      const int value = static_cast<int>(n);
      auto& ink = key == "image_background" ? style.background_color :
                  key == "border_ink" ? style.border_color : style.foreground_color;
      ink = cgpui::rgb(value >> 16, (value >> 8) & 255, value & 255);
    } else if (key == "run_em" && n > 0 && n <= 256)
      style = style.with_font({.family="Ahem"}).with_font_size(n);
    else if (key == "no_box") no_box = n != 0;
    else if (key == "grid") grid.container = n != 0;
    else if (key == "grid_item") grid.item = n != 0;
    else if (key == "measure_text") measure_text = n != 0;
    else if (key == "block_host") block_host = n != 0;
    else if (key == "inline_em") inline_em = n;
    else if (key == "empty_line_height" && n > 0) empty_line_height = n;
    else if (key == "editable_line" && n > 0) editable_line = n;
    else if (key == "radio_em" || key == "checkbox_em") { toggle_em = n; radio = key == "radio_em"; }
    else if (key == "measure_baseline") measure_baseline = n != 0;
    else if (key == "shrink_to_fit") shrink_to_fit = n != 0;
    else if (key == "float_left") item.float_left = n != 0;
    else if (key == "float_right") item.float_right = n != 0;
    else if (key == "clear_both") item.clear_both = n != 0;
    else if (key == "gutter_x" && n >= 0) item.scrollbar_gutters.width = n;
    else if (key == "gutter_y" && n >= 0) item.scrollbar_gutters.height = n;
    else if (key == "inline_block") item.inline_block = n != 0;
    else if (key == "nowrap") item.nowrap = n != 0;
    else if (key == "contain_strict" && n == 1)
      item.containment = css_detail::checked(cgpui::parse_grid_template("contain:strict")).containment;
    else if ((key == "contain_layout_size" || key == "contain_size") && n == 1)
      item.containment = css_detail::checked(cgpui::parse_grid_template(
          key == "contain_size" ? "contain:size" : "contain:layout size")).containment;
    else if (key == "svg_ratio_only") item.svg_ratio_only = n != 0;
    else if (key == "svg_no_ratio") item.svg_no_ratio = n != 0;
    else if (key == "absolute") style.position = cgpui::Position::absolute;
    else if (key == "fixed" && n == 1) style.position = cgpui::Position::fixed;
    else if (key == "positioned") placement.stack_level_zero = n != 0;
    else if (key == "relative_container") placement.relative_container = n != 0;
    else if (key == "clip_overflow") style.overflow = cgpui::Overflow::hidden;
    else if (key == "scrollable_x") placement.scrollable_x = n != 0;
    else if (key == "scrollable_y") placement.scrollable_y = n != 0;
    else if (key == "ratio") placement.aspect_ratio = cgpui::GridAspectRatio{n, 1};
    else if (key == "image_width") image.width = n;
    else if (key == "image_height") image.height = n;
    else if (!text_field(text, key, n)) edge_field(style, placement, item, key, n);
  }
};

inline Box read_box(std::istream& input, std::size_t visited, int depth, int& count) {
  using namespace cgpui;
  std::string encoded;
  int fields;
  if (!(input >> encoded >> fields >> count) || fields < 0 || fields > 1200 || count < 0 ||
      count > 10000 || visited > 100000 || depth > 80)
    throw std::runtime_error("invalid flex tree");
  Box b;
  const auto declarations = css_detail::decode(encoded);
  b.item = css_detail::checked(parse_flex_item(declarations, {}, true));
  for (int i = 0; i < fields; ++i) {
    std::string key;
    float n;
    if (!(input >> key >> n)) throw std::runtime_error("invalid flex field");
    b.set(key, n);
  }
  if (b.measure_text && (depth || b.text.values.empty()))
    throw std::runtime_error("invalid intrinsic text control");
  if (!b.text.values.empty() && !b.grid.item) preserve_run_width(b.style, b.placement.limits);
  if (b.block_host) {
    if (depth || b.flex || b.measure_text || (!b.form.flow_root && !b.inline_em && count > 1))
      throw std::runtime_error("unsupported single-child block");
    const auto size = b.style.preferred_size;
    if (size.width > 0) b.style.min_size.width = b.style.max_size.width = size.width;
    if (size.height > 0) b.style.min_size.height = b.style.max_size.height = size.height;
  }
  if (b.measure_baseline && !b.measure_text)
    throw std::runtime_error("baseline measurement requires an isolated text control");
  if (b.grid.container && (b.flex || !b.text.values.empty() || b.image.width || b.image.height))
    throw std::runtime_error("not a nested grid");
  b.grid.parse(declarations, b.placement);
  b.form.sizes(b.placement.limits);
  if (!b.text.values.empty() && (count || (!depth && !b.measure_text) || b.flex || b.image.width || b.image.height))
    throw std::runtime_error("not a text leaf");
  auto& css = b.css;
  css = css_detail::checked(parse_flex_style(declarations, {}, true));
  css.empty_line_height = b.editable_line;
  if (depth) {
    b.placement.rtl = css.rtl;
    b.placement.text_orientation = css.upright ? GridTextOrientation::upright :
        css.sideways_text ? GridTextOrientation::sideways : GridTextOrientation::mixed;
    b.placement.writing_mode = placement_mode(css.writing_mode);
  }
  css.inline_flex |= b.shrink_to_fit;
  return b;
}

inline void apply_box(cgpui::Element& node, const Box& b) {
  node.set_position(b.style.position);
  node.set_inset(b.style.inset);
  node.set_grid_placement(b.placement);
  auto item = b.item;
  item.quirks_percentage_height = b.form.quirks;
  node.set_flex_item(item);
}

} // namespace flex_wpt
