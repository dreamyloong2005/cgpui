#include "grid_css_value_internal.hpp"

namespace cgpui::grid_css {
namespace {

constexpr std::string_view field_names[] = {
    "grid-template-rows", "grid-template-columns", "grid-template-areas",
    "grid-auto-rows", "grid-auto-columns", "grid-auto-flow",
    "grid-row-start", "grid-column-start", "grid-row-end", "grid-column-end",
    "row-gap", "column-gap",
    "align-items", "justify-items", "align-content", "justify-content",
    "align-self", "justify-self", "display", "inline-size", "block-size",
    "min-inline-size", "min-block-size", "max-inline-size", "max-block-size",
    "writing-mode", "text-orientation",
    "direction", "order", "z-index", "aspect-ratio", "break-before", "break-after", "break-inside",
    "widows", "orphans",
    "margin-top", "margin-right", "margin-bottom", "margin-left",
    "margin-inline-start", "margin-inline-end", "margin-block-start", "margin-block-end",
    "top", "right", "bottom", "left",
    "inset-inline-start", "inset-inline-end", "inset-block-start", "inset-block-end",
    "padding-top", "padding-right", "padding-bottom", "padding-left",
    "padding-inline-start", "padding-inline-end", "padding-block-start", "padding-block-end",
    "min-width", "min-height", "max-width", "max-height", "width", "height",
    "overflow-x", "overflow-y", "overflow-inline", "overflow-block",
    "contain", "container-type",
    "grid-lanes-direction", "grid-lanes-pack", "fit-tolerance"
};
static_assert(std::size(field_names) == field_count);

} // namespace

std::string_view field_name(Field field) { return field_names[field]; }

Fields longhands(std::string_view name) {
  if (name == "grid-lanes") return {lane_direction, rows, columns, areas};
  if (name == "grid") return {rows, columns, areas, auto_rows, auto_columns, flow};
  if (name == "grid-template") return {rows, columns, areas};
  if (name == "grid-area") return {row_start, column_start, row_end, column_end};
  if (name == "grid-row") return {row_start, row_end};
  if (name == "grid-column") return {column_start, column_end};
  if (name == "gap" || name == "grid-gap") return {row_gap, column_gap};
  if (name == "grid-row-gap") return {row_gap};
  if (name == "grid-column-gap") return {column_gap};
  if (name == "place-items") return {align_items, justify_items};
  if (name == "place-self") return {align_self, justify_self};
  if (name == "overflow") return {overflow_x, overflow_y};
  if (name == "place-content") return {align_content, justify_content};
  if (name == "margin") return {margin_top, margin_right, margin_bottom, margin_left};
  if (name == "inset") return {inset_top, inset_right, inset_bottom, inset_left};
  if (name == "padding") return {padding_top, padding_right, padding_bottom, padding_left};
  if (name == "margin-inline") return {margin_inline_start, margin_inline_end};
  if (name == "margin-block") return {margin_block_start, margin_block_end};
  if (name == "inset-inline") return {inset_inline_start, inset_inline_end};
  if (name == "inset-block") return {inset_block_start, inset_block_end};
  if (name == "padding-inline") return {padding_inline_start, padding_inline_end};
  if (name == "padding-block") return {padding_block_start, padding_block_end};
  for (int i = 0; i < field_count; ++i) {
    if (name == field_names[i]) return {static_cast<Field>(i)};
  }
  return {};
}

const std::string& Values::get(Field field) const {
  static const std::string defaults[] = {
      "none", "none", "none", "auto", "auto", "row",
      "auto", "auto", "auto", "auto", "normal", "normal",
      "normal", "normal", "normal", "normal", "auto", "auto",
      "inline", "auto", "auto", "auto", "auto", "none", "none",
      "horizontal-tb", "mixed", "ltr", "0", "auto", "auto",
      "auto", "auto", "auto", "2", "2",
      "0px", "0px", "0px", "0px", "0px", "0px", "0px", "0px",
      "auto", "auto", "auto", "auto", "auto", "auto", "auto", "auto",
      "0px", "0px", "0px", "0px", "0px", "0px", "0px", "0px",
      "auto", "auto", "none", "none", "auto", "auto",
      "visible", "visible", "visible", "visible",
      "none", "normal",
      "normal", "normal", "normal"
  };
  static_assert(std::size(defaults) == field_count);
  return fields[field].assigned ? fields[field].text : defaults[field];
}

} // namespace cgpui::grid_css
