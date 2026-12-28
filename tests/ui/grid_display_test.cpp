#include "cgpui/ui/grid_display.hpp"
#include "cgpui/ui/grid_text.hpp"
#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
void check(std::string_view css, std::string_view expected) {
  auto result = cgpui::grid_item_display(css);
  if (!result || *result != expected)
    throw std::runtime_error(std::string(css) + ": " + (result ? *result : result.error().message));
}

void first_lines() {
  using namespace cgpui;
  const GridTextScope ancestor{.first_letter=110};
  const GridTextScope grid{.grid_container=true, .first_line=120};
  const GridTextScope item{.first_line=35, .first_letter=42};
  const GridTextScope through[]{ancestor, grid, item};
  const GridTextScope next[]{ancestor, {.preceding_content=true}};
  if (grid_text_first_height(20, through).value() != 42 ||
      grid_text_first_height(20, std::span(through, 2)).value() != 20 ||
      grid_text_first_height(20, next).value() != 20 ||
      grid_text_first_height(20, std::span(through, 1)).value() != 110 ||
      grid_text_first_height(-1, next))
    throw std::runtime_error("first-line or first-letter crossed a formatting boundary");
  if (!grid_anonymous_text(" \t\n").empty() ||
      grid_anonymous_text(" a\r\n  b  ") != "a b" || grid_anonymous_text("\xc2\xa0").empty())
    throw std::runtime_error("wrong anonymous text item generation");
}

void first_colors() {
  using namespace cgpui;
  const Color black{}, red{1}, green{0, 1}, blue{0, 0, 1};
  const GridTextScope path[]{
      {.first_letter_color = red},
      {.grid_container = true, .first_line_color = red, .first_letter_color = red},
      {.first_line_color = blue},
      {.first_letter_color = green},
      {.preceding_content = true, .first_letter_color = blue}};
  const auto anonymous = grid_text_first_colors(green, std::span(path, 2));
  const auto direct = grid_text_first_colors(black, std::span(path, 3));
  const auto nested = grid_text_first_colors(black, std::span(path, 4));
  const auto sibling = grid_text_first_colors(red, path);
  if (anonymous.first_line.g != 1 || anonymous.first_letter.g != 1 ||
      direct.first_line.b != 1 || direct.first_letter.b != 1 ||
      nested.first_line.b != 1 || nested.first_letter.g != 1 ||
      sibling.first_line.r != 1 || sibling.first_letter.b != 1)
    throw std::runtime_error("first-letter or first-line color escaped its formatting context");
}

void formatting_context() {
  using namespace cgpui;
  const auto grid = parse_grid_template("display:inline-grid;column-width:50px;column-gap:7px");
  if (!grid || !grid->columns.empty() || grid->column_gap != 7 ||
      !parse_grid_template("column-width:auto") || !parse_grid_template("column-width:0") ||
      !parse_grid_template("column-width:calc(2em - 1px)"))
    throw std::runtime_error("multicol width created Grid tracks or reset the shared column gap");
  for (auto value : {"10%", "calc(20% + 5px)", "-1px", "1fr", "auto 2", "3"}) {
    if (parse_grid_template(std::string("column-width:") + value))
      throw std::runtime_error("invalid column width accepted");
  }
  const std::string base = "order:3; align-self:end;grid-column:2;";
  const auto expected = serialize_grid_css(parse_grid_placement(base).value());
  for (auto css : {"float:left;clear:both", "float:inline-start;clear:inline-end",
                   "vertical-align:125px", "vertical-align:-0.5em", "vertical-align:-20%",
                   "vertical-align:middle", "vertical-align:initial;clear:unset"}) {
    const auto item = parse_grid_placement(base + css);
    if (!item || serialize_grid_css(*item) != expected)
      throw std::runtime_error("flow properties changed Grid placement or alignment");
  }
  for (auto css : {"float:both", "clear:top", "vertical-align:auto", "vertical-align:2fr",
                   "vertical-align:top 3px", "float:left right"}) {
    if (parse_grid_placement(css)) throw std::runtime_error(css);
  }
}

void minimums() {
  using namespace cgpui;
  using S = std::string_view;
  const S through[]{"display:inline-grid", "display:contents", "display:inline"};
  const S ancestor[]{"display:none", "display:grid", "display:block"};
  const S none[]{"display:grid", "display:none"};
  const S intervening[]{"display:grid", "display:block", "display:table"};
  for (auto key : {"min-width", "min-height"}) {
    const GridCssRule rule{"min-width:auto; min-height:auto"};
    if (grid_item_resolved_minimum(through, rule, key).value() != "auto" ||
        grid_item_resolved_minimum(none, rule, key).value() != "0px" ||
        grid_item_resolved_minimum(ancestor, rule, key).value() != "0px" ||
        grid_item_resolved_minimum(intervening, rule, key))
      throw std::runtime_error("incorrect box generation for automatic minimum");
  }
  if (grid_item_resolved_minimum(none, {"min-width:2em", {.em = 12}}, "min-width").value() != "24px")
    throw std::runtime_error("suppression must not zero explicit minimum");
}
} // namespace

int main() {
  using namespace cgpui;
  try {
    minimums();
    first_lines();
    first_colors();
    formatting_context();
    check("", "block");
    check("display: inline-table; float: left", "table");
    check("float:right;display:inline", "block");
    check("display:flex;float:inline-start", "flex");
    check("display:table-cell", "block");
    check("display:ruby-text-container", "block");
    check("display:inline-block", "block");
    check("display:flow-root inline", "block");
    check("display:run-in flow-root", "block");
    check("display:flow-root", "flow-root");
    check("display:inline flow list-item", "list-item");
    check("display:list-item flow-root block", "flow-root list-item");
    check("display:ruby", "block ruby");
    check("display:contents", "contents");
    check("display:none", "none");
    check("DISPLAY: GRID /**/ INLINE !important; display:table", "grid");
    check("display:initial", "block");
    check("display:unset", "block");
    check("display:inline-grid", "grid");
    if (grid_css_value("display:inline-grid", "display", {}, true).value() != "inline-grid" ||
        parse_grid_template("display:initial"))
      throw std::runtime_error("item blockification leaked into grid container CSS");

    for (auto css : {"display:", "display:grid list-item", "display:inline-table flow",
                     "display:flow grid", "display:inline block", "display:table-cell inline",
                     "display:inherit", "display:revert-layer", "float:top", "invalid:grid"}) {
      if (grid_item_display(css)) throw std::runtime_error(css);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
