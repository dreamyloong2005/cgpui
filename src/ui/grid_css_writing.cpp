#include "grid_css_units_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui::grid_css {

// Logical units and properties depend on the box's final writing context.
// Only determine axes here. The declaration parser still validates each
// value, including overridden declarations, and retains its source offset.
void prepare_writing(GridCssContext& c, std::span<const Token> tokens) {
  struct Keyword {
    std::string_view value;
    bool important = false;
    void assign(std::span<const Token> block) {
      const bool priority = is_important(block);
      if (!important || priority) {
        value = block[2].text;
        important = priority;
      }
    }
  };
  Keyword mode, orientation, direction;
  while (!tokens.empty()) {
    const auto block = next_declaration(tokens);
    if (block.size() < 3) continue;
    const auto& name = block.front().text;
    if (equal(name, "direction")) direction.assign(block);
    else if (equal(name, "writing-mode")) mode.assign(block);
    else if (equal(name, "text-orientation")) orientation.assign(block);
  }
  if (equal(direction.value, "rtl")) c.inherited_rtl = true;
  else if (equal(direction.value, "ltr") || equal(direction.value, "initial")) c.inherited_rtl = false;
  if (auto writing = writing_mode_keyword(mode.value)) c.inherited_writing_mode = *writing;
  else if (equal(mode.value, "initial")) c.inherited_writing_mode = GridWritingMode::horizontal_tb;
  if (equal(orientation.value, "upright")) c.inherited_text_orientation = GridTextOrientation::upright;
  else if (equal(orientation.value, "sideways")) c.inherited_text_orientation = GridTextOrientation::sideways;
  else if (equal(orientation.value, "mixed") || equal(orientation.value, "initial"))
    c.inherited_text_orientation = GridTextOrientation::mixed;
}

void item_writing(std::string_view name, Cursor& in, GridPlacement& p) {
  Container style{GridTemplate::css()};
  container_property(name, in, style);
  const bool inherit = !in.wide.empty() && !equal(in.wide, "initial");
  if (name == "direction") {
    if (inherit) p.rtl.reset();
    else p.rtl = style.grid.rtl;
  } else if (name == "writing-mode") {
    if (inherit) p.writing_mode.reset();
    else p.writing_mode = style.grid.writing_mode;
  } else {
    if (inherit) p.text_orientation.reset();
    else p.text_orientation = style.grid.text_orientation;
  }
}

} // namespace cgpui::grid_css
