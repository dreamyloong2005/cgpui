#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void check(std::string_view declarations, std::string_view property, std::string_view expected,
           bool computed = false, cgpui::GridCssContext context = {}) {
  const auto result = cgpui::grid_css_value(declarations, property, context, computed);
  if (!result || *result != expected)
    throw std::runtime_error(std::string(declarations) + " -> " + std::string(property) +
        " expected [" + std::string(expected) + "] got [" +
        (result ? *result : result.error().message) + "]");
}

void placement() {
  check("margin:-2em auto calc(5px - 10px) -10%", "margin", "-32px auto -5px -10%", true);
  check("padding:1px 2px;padding-top:3px", "padding", "3px 2px 1px");
  check("padding:0; padding-right:initial", "padding-right", "0px", true);
  check("aspect-ratio:1/2 auto", "aspect-ratio", "auto 1 / 2");
  check("aspect-ratio:1.25", "aspect-ratio", "1.25 / 1");
  check("aspect-ratio:calc(2.5 + 1) / 2", "aspect-ratio", "3.5 / 2", true);
  check("aspect-ratio:3/4;aspect-ratio:initial", "aspect-ratio", "auto", true);
  for (auto value : {"-1 / 2", "1px / 2", "2 /", "auto auto", "1 / -1"}) {
    if (cgpui::parse_grid_placement(std::string("aspect-ratio:") + value))
      throw std::runtime_error("invalid ratio accepted");
  }
  const auto p = cgpui::parse_grid_placement("aspect-ratio:auto 3/4").value();
  const auto q = cgpui::parse_grid_placement(cgpui::serialize_grid_css(p)).value();
  if (!q.aspect_ratio || !q.aspect_ratio->prefer_natural ||
      q.aspect_ratio->width != 3 || q.aspect_ratio->height != 4)
    throw std::runtime_error("ratio round trip");
  check("grid-row: 2 a / auto", "grid-row", "2 a");
  check("grid-row: a / auto", "grid-row", "a / auto");
  check("grid-area: a / b / a / b", "grid-area", "a / b");
  check("grid-area: a / b / auto", "grid-area", "a / b / auto");
  check("grid-area: 1 / b / auto / b", "grid-area", "1 / b");
  check("grid-area: 1 / b", "grid-column-end", "b");
  check("grid-column: span 1 left / right 2 span", "grid-column", "span left / span 2 right");
  check(R"(grid-row: \32nd / \32 nd)", "GRID-ROW", R"(\32 nd)");
  check("grid-column: span calc(sibling-index() - 2)", "grid-column",
        "span calc(-2 + sibling-index())");
  check("grid-column: span calc(sibling-index() - 2)", "grid-column", "span 1", true);
  check("grid-column: span min(-1, 6)", "grid-column-start", "span calc(-1)");
  check("grid-column: calc(10 + (sign(2cqw - 10px) * 5)) a", "grid-column-start",
        "5 a", true, {.container_width = 100});
}

void definitions() {
  check("block-size: FIT-CONTENT; inline-size:auto", "block-size", "fit-content");
  check("block-size: initial", "block-size", "auto", true);
  check("grid-template-areas: 'foo...bar' '\\9 a  b\\9 c'", "grid-template-areas",
        R"("foo . bar" "a b c")");
  check("grid-template: [] 'a' auto [a] [b] 'b' 1fr / [] 0 []", "grid-template",
        R"("a" [a b] "b" 1fr / 0px)");
  check("grid-template: [] 'a' auto [a] [b] 'b' 1fr / [] 0 []", "grid-template-rows",
        "auto [a b] 1fr");
  check("grid-template: subgrid [] repeat(2, [x] []) / none", "grid-template-rows",
        "subgrid [] repeat(2, [x] [])");
  check("grid: auto-flow auto / 1fr 10px", "grid", "none / 1fr 10px");
  check("grid: dense auto-flow 20px / 1fr 10px", "grid", "auto-flow dense 20px / 1fr 10px");
  check("grid: auto-flow dense / 4px", "grid-auto-flow", "dense");
  check("grid: none / auto-flow 4px; grid-auto-rows: 2px", "grid", "");
  check("grid: none / auto-flow 4px; grid-template-columns: 1px", "grid", "");
  check("grid-template-rows:auto auto; grid-template-areas:'a' 'b'; grid-template-columns:4px",
        "grid-template", R"("a" "b" / 4px)");
  check("grid-template: auto / auto; grid-template-areas: 'a' 'b'", "grid-template", "");
  check("grid-template: 'a'; grid-template-columns: repeat(1, auto)", "grid-template", "");
}

void units() {
  check("min-width:2em", "min-width", "32px", true);
  check("max-height:calc(50% - 3px)", "max-height", "calc(50% - 3px)", true);
  check("min-width:max-content;min-width:unset", "min-width", "auto", true);
  check("max-height:4em;max-height:initial", "max-height", "none", true);
  if (cgpui::parse_grid_placement("min-width:-1px") ||
      cgpui::parse_grid_placement("max-height:auto"))
    throw std::runtime_error("invalid minimum or maximum");
  const auto list = "grid-template-columns: [] repeat(1, [a] 2em []) 1fr [b] 30%";
  check(list, "grid-template-columns", "repeat(1, [a] 2em) 1fr [b] 30%");
  check(list, "grid-template-columns", "repeat(1, [a] 16px) 1fr [b] 30%", true, {.em = 8});
  const auto calc = "grid-auto-rows: minmax(calc(10px - 0.5em), fit-content)";
  if (cgpui::grid_css_value(calc, "grid-auto-rows"))
    throw std::runtime_error("invalid track accepted");
  check("grid-auto-rows: fit-content(calc(10px - 0.5em))", "grid-auto-rows",
        "fit-content(calc(-0.5em + 10px))");
  check("grid-auto-rows: fit-content(calc(10px - 0.5em))", "grid-auto-rows",
        "fit-content(0px)", true, {.em = 40});
  check("grid-template: calc(2 * 2em) / 1in", "grid-template", "calc(4em) / 1in");
  check("grid-template: calc(2 * 2em) / 1in", "grid-template", "64px / 96px", true);
  check("grid-column-gap: 1rem; row-gap: 16px", "gap", "16px 1rem");
  check("grid-column-gap: 1rem; row-gap: 16px", "gap", "16px", true);
}

void declaration_text() {
  const auto verify = [](std::string_view css, std::string_view expected) {
    const auto text = cgpui::grid_css_text(css);
    if (!text || *text != expected || cgpui::grid_css_text(*text).value() != expected)
      throw std::runtime_error("declaration serialization: " + (text ? *text : text.error().message));
  };
  verify("grid: auto-flow / 10px; grid-template-rows: 20px", "grid: 20px / 10px;");
  verify("grid: 10px / auto; grid-template-columns: 20px", "grid: 10px / 20px;");
  verify("grid: 30px 40px / 50px 60px; grid-auto-flow: column",
         "grid-template: 30px 40px / 50px 60px; grid-auto-rows: auto; "
         "grid-auto-columns: auto; grid-auto-flow: column;");
  verify("grid-area: x; grid-column: span 2 !important; gap: 10px 10px",
         "grid-row: x; grid-column: span 2 !important; gap: 10px;");
  verify("display:inline grid; place-self: first baseline center; margin: auto 0; order:+4",
         "display: inline-grid; place-self: baseline center; margin: auto 0px; order: 4;");
  verify("grid-auto-flow: dense; grid-auto-columns: initial !important",
         "grid-auto-flow: dense; grid-auto-columns: initial !important;");
}

void inheritance() {
  using cgpui::GridCssRule;
  const GridCssRule parent{
      "grid-template:[s] 'a' 2em [e] / 1em;grid-area:box;direction:rtl;"
      "writing-mode:vertical-rl;text-orientation:upright", {.em = 10}};
  const GridCssRule tree[]{
      parent, {"grid:inherit;grid-area:inherit;direction:unset;writing-mode:revert", {.em = 30}},
      {"grid:inherit!important;grid-template-columns:7em;grid-area:inherit;direction:initial"}};
  const auto check = [&](std::string_view prop, std::string_view expected) {
    const auto result = cgpui::grid_computed_value(tree, prop);
    if (!result || *result != expected)
      throw std::runtime_error("inherited " + std::string(prop) + ": " +
                               (result ? *result : result.error().message));
  };
  check("grid-template", R"([s] "a" 20px [e] / 10px)");
  check("GRID-AREA", "box");
  check("writing-mode", "vertical-rl");
  check("direction", "ltr");
  check("text-orientation", "upright");
  const GridCssRule reset[]{parent, {"grid-template-rows:unset;grid-column:initial"}};
  if (cgpui::grid_computed_value(reset, "grid").value() != "none" ||
      cgpui::grid_computed_value(reset, "grid-area").value() != "auto" ||
      cgpui::grid_computed_value(reset, "direction").value() != "rtl" ||
      cgpui::grid_computed_value({}, "grid") ||
      cgpui::grid_computed_value(reset, "unknown-property"))
    throw std::runtime_error("CSS inheritance defaulting");
}

void cascade() {
  check("grid-template: none", "grid", "");
  check("grid-template: none", "grid", "none", true);
  check("grid: initial", "grid", "initial");
  check("grid: initial; grid-auto-flow: row", "grid", "");
  check("grid: initial; grid-auto-flow: row", "grid", "none", true);
  check("grid-row: 1 / 4; grid-row-start: 2 !important; grid-row-start: 3", "grid-row", "");
  check("grid-row: 1 / 4; grid-row-start: 2 !important; grid-row-start: 3", "grid-row",
        "2 / 4", true);
  check("grid: none; grid-row: 3; grid-auto-flow: inherit", "grid", "");
}

} // namespace

int main() {
  try {
    placement();
    definitions();
    units();
    cascade();
    inheritance();
    declaration_text();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
