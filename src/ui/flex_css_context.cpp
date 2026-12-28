#include "flex_css_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui::flex_css {

// A caller may supply the inherited axes without a declaration block.
// Preserve them for CSS-wide keywords as well as omitted declarations.
Block root_style(const GridCssContext& context) {
  Block root{.computed = true};
  root.fields[writing_mode].value = grid_css::writing_mode_name(context.inherited_writing_mode);
  root.fields[bidi].value = context.inherited_rtl ? "rtl" : "ltr";
  const auto text = context.inherited_text_orientation;
  root.fields[text_orientation].value = text == GridTextOrientation::upright ? "upright" :
      text == GridTextOrientation::sideways ? "sideways" : "mixed";
  return root;
}

void inherit_axes(GridCssContext& context, const Block& parent) {
  // Grid's unit parser applies any local writing-mode on top of these axes.
  context.inherited_writing_mode = grid_css::writing_mode_keyword(parent.get(writing_mode))
      .value_or(GridWritingMode::horizontal_tb);
  context.inherited_rtl = parent.get(bidi) == "rtl";
  const auto text = parent.get(text_orientation);
  context.inherited_text_orientation = text == "upright" ? GridTextOrientation::upright :
      text == "sideways" ? GridTextOrientation::sideways : GridTextOrientation::mixed;
}

void blockify(Block& style, bool item) {
  const auto pos = style.get(position);
  if (!item && pos != "absolute" && pos != "fixed" && style.get(floating) == "none") return;
  const auto box = style.get(display);
  auto& value = style.fields[display].value;
  if (box == "inline-flex" || box == "inline-grid" || box == "inline-table")
    value = box.substr(7);
  else if (box == "-webkit-inline-box") value = "-webkit-box";
  // CSS Display §2.7: blockify internal table boxes before anonymous
  // table fixup, so generated items do not acquire a table wrapper.
  else if (box == "inline" || box == "inline-block" || box.starts_with("table-"))
    value = "block";
}

} // namespace cgpui::flex_css
