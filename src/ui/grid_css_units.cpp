#include "grid_css_units_internal.hpp"
#include "grid_math_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_css {

std::span<const Token> next_declaration(std::span<const Token>& tokens) {
  std::size_t n = 0;
  while (n < tokens.size() && (tokens[n].kind != Kind::symbol || tokens[n].text != ";")) ++n;
  const auto block = tokens.first(n);
  tokens = tokens.subspan(n + (n < tokens.size()));
  return block;
}

bool is_important(std::span<const Token> block) {
  return block.size() >= 2 && block.back().kind == Kind::ident && equal(block.back().text, "important") &&
         block[block.size() - 2].kind == Kind::symbol && block[block.size() - 2].text == "!";
}

void prepare_units(GridCssContext& c, std::span<const Token> tokens) {
  for (float length : {c.em, c.rem, c.ex, c.ch, c.rex, c.rch, c.cap, c.rcap, c.lh, c.rlh,
                       c.ic.value_or(0), c.ric.value_or(0), c.viewport_width, c.viewport_height,
                       c.container_width, c.container_height, c.query_width.value_or(0),
                       c.query_height.value_or(0), c.small_viewport.value_or(Size{}).width,
                       c.small_viewport.value_or(Size{}).height, c.dynamic_viewport.value_or(Size{}).width,
                       c.dynamic_viewport.value_or(Size{}).height}) {
    if (length < 0 || !std::isfinite(length))
      throw Failure{0, "invalid length conversion context"};
  }
  if (c.sibling_index <= 0 || c.sibling_count <= 0)
    throw Failure{0, "sibling index and count must be positive"};
  prepare_writing(c, tokens);
}

float px_per_unit(Cursor& in) {
  const auto& c = in.context;
  std::string_view unit = in.peek().text;
  if (equal(unit, "px")) return 1;
  if (equal(unit, "in")) return 96;
  if (equal(unit, "cm")) return 96 / 2.54F;
  if (equal(unit, "mm")) return 96 / 25.4F;
  if (equal(unit, "q")) return 96 / 101.6F;
  if (equal(unit, "pt")) return 96 / 72.0F;
  if (equal(unit, "pc")) return 16;
  if (equal(unit, "em")) return c.em;
  if (equal(unit, "rem")) return c.rem;
  if (equal(unit, "ch")) return c.ch;
  if (equal(unit, "rch")) return c.rch;
  if (equal(unit, "ex")) return c.ex;
  if (equal(unit, "rex")) return c.rex;
  if (equal(unit, "cap")) return c.cap;
  if (equal(unit, "rcap")) return c.rcap;
  if (equal(unit, "ic")) return c.ic.value_or(c.em);
  if (equal(unit, "ric")) return c.ric.value_or(c.rem);
  if (equal(unit, "lh")) return c.lh;
  if (equal(unit, "rlh")) return c.rlh;

  Size basis{c.viewport_width, c.viewport_height};
  const auto small = c.small_viewport.value_or(basis);
  if (equal(unit.substr(0, 2), "cq")) {
    // Each query axis can have a different eligible ancestor. Missing
    // axes use the small viewport, not the current dynamic viewport.
    basis = {c.query_width.value_or(c.container_width ? c.container_width : small.width),
             c.query_height.value_or(c.container_height ? c.container_height : small.height)};
    unit.remove_prefix(2);
  } else if (equal(unit.substr(0, 1), "v")) {
    unit.remove_prefix(1);
  } else {
    if (equal(unit.substr(0, 2), "sv")) basis = small;
    else if (equal(unit.substr(0, 2), "dv")) basis = c.dynamic_viewport.value_or(basis);
    else if (!equal(unit.substr(0, 2), "lv")) in.fail("unsupported length unit");
    unit.remove_prefix(2);
  }
  const bool horizontal = c.inherited_writing_mode == GridWritingMode::horizontal_tb;
  if (equal(unit, "w")) return basis.width / 100;
  if (equal(unit, "h")) return basis.height / 100;
  if (equal(unit, "i")) return (horizontal ? basis.width : basis.height) / 100;
  if (equal(unit, "b")) return (horizontal ? basis.height : basis.width) / 100;
  if (equal(unit, "min")) return std::min(basis.width, basis.height) / 100;
  if (equal(unit, "max")) return std::max(basis.width, basis.height) / 100;
  in.fail("unsupported length unit");
}

} // namespace cgpui::grid_css
