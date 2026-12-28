#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void value(std::string_view property, std::string_view input, std::string_view specified,
           std::string_view computed) {
  const auto css = std::string(property) + ":" + std::string(input);
  const auto local = grid_css_value(css, property);
  if (!local || *local != specified)
    throw std::runtime_error(css + ": " + (local ? *local : local.error().message));
  for (auto text : {css, grid_css_text(css).value()}) {
    const auto result = grid_css_value(text, property, {}, true);
    if (!result || *result != computed)
      throw std::runtime_error(text + ": " + (result ? *result : result.error().message));
  }
}

void grammar() {
  value("grid-column", "round(-1.5)", "calc(-1)", "-1");
  value("grid-column", "span round(UP,1.2,1) x", "span calc(2) x", "span 2 x");
  value("grid-row", "round(down, -1.5, -1)", "calc(-2)", "-2");
  value("grid-template-columns", "repeat(round(2.5), 10px)", "repeat(calc(3), 10px)",
        "repeat(3, 10px)");
  value("grid-auto-columns", "round(nearest,50%,1em)", "round(50%, 1em)", "round(50%, 16px)");
  value("grid-auto-columns", "round(up,1.7em,1em)", "round(up, 1.7em, 1em)", "32px");
  value("grid-auto-rows", "round(to-zero,10px,3px)", "calc(9px)", "9px");
  value("grid-auto-rows", "mod(46%, 10%)", "mod(46%, 10%)", "6%");
  value("gap", "mod(-18px, 5px)", "calc(2px)", "2px");
  value("margin-left", "rem(-18px, 5px)", "calc(-3px)", "-3px");
  value("margin-left", "mod(18px, -5px)", "calc(-2px)", "-2px");
  value("margin-left", "round(-15px, -10px)", "calc(-10px)", "-10px");
  value("grid-auto-rows", "calc(13px + round(14px, 0px))", "calc(NaN * 1px)", "0px");
  value("grid-auto-rows", "min(5px, mod(1px,0px))", "calc(NaN * 1px)", "0px");
  value("grid-auto-rows", "calc(10px * round(nearest, sign(50% - 50px), 1))",
        "calc(10px * round(sign(50% - 50px)))", "calc(10px * round(sign(50% - 50px)))");
  for (auto input : {"round()", "round(1px)", "round(5%)", "round(up 1px, 2px)",
                     "round(away, 1px, 2px)", "round(5px, 1)", "round(5px, 1px, 2px)",
                     "round(1fr, 1fr)", "mod(1px)", "mod(1px, 1)", "rem(5, 2px)",
                     "rem(2px, 1px, 1px)", "mod(1, 2)"}) {
    const auto css = std::string("grid-auto-columns:") + input;
    if (parse_grid_template(css) || grid_css_text(css)) throw std::runtime_error("accepted " + css);
  }
}

void layout() {
  // Percentages resolve before stepping; a zero interval poisons the
  // entire calculation, not just the nested remainder (§10.9.1).
  const auto css = "grid-template-columns:round(up, 25%, 10px) round(down, 25%, -10px) "
                   "mod(50% - 54px, 10px) calc(10px + rem(50% - 54px, 10px)) "
                   "calc(10px + rem(3px, 50% - 50px)) calc(10px * round(up, sign(50% - 50px)));"
                   "column-gap:round(10%, 6px)";
  const auto spec = parse_grid_template(css).value();
  const auto check = [](const GridTemplate& spec, float width, std::string_view sizes, float gap) {
    GridElement grid(spec, {.base = {.preferred_size = {width, 20}}});
    const auto tracks = grid.layout_grid({}).columns;
    if (tracks.resolved_css() != sizes || tracks.offsets.at(1) - tracks.sizes.at(0) != gap)
      throw std::runtime_error("unexpected stepped tracks or gap: " + tracks.resolved_css());
  };
  for (const auto& t : {spec, parse_grid_template(serialize_grid_css(spec)).value(),
                        parse_grid_template(grid_css_text(css).value()).value()}) {
    check(t, 40, "10px 10px 6px 6px 13px 0px", 6);
    check(t, 100, "30px 20px 6px 6px 0px 0px", 12);
    check(t, 140, "40px 30px 6px 16px 13px 10px", 12);
    check(zoom_grid_template(t, 2).value(), 280, "80px 60px 12px 32px 26px 20px", 24);
  }
  check(parse_grid_template("grid-template-columns:repeat(auto-fill, round(25%, 10px))").value(),
        100, "30px 30px 30px", 0);
}

void zero_basis() {
  // Even when both arguments have the same unit, a percentage interval
  // can resolve to zero. Folding it before adding 10px loses the NaN.
  for (std::string name : {"mod", "rem", "round"}) {
    const auto expression = "calc(10px + " + name + "(35%, 10%))";
    const auto limit = parse_grid_placement("width:" + expression).value().limits.width.value();
    if (limit.resolve(0) != 0 || limit.resolve(100) != (name == "round" ? 50 : 15))
      throw std::runtime_error(expression + ": zero-width result " + std::to_string(limit.resolve(0)));
    value("width", expression, expression, expression);
  }
}

void decimal_intervals() {
  value("grid-auto-rows", "round(up, 0.3px, 0.1px)", "calc(0.3px)", "0.3px");
  value("grid-auto-rows", "round(0.75px, 0.3px)", "calc(0.9px)", "0.9px");
  value("grid-auto-rows", "mod(100px, 0.1px)", "calc(0px)", "0px");
  value("grid-auto-rows", "round(down, 1.5px, 0.3px)", "calc(1.5px)", "1.5px");
  // Neither an epsilon nor CSSOM's six-place formatting can distinguish these.
  const auto t = parse_grid_template(
      "grid-template-columns:round(up, 0.30000004px, 0.1px) mod(100%, 0.1px) "
      "calc(10px * mod(sign(50%), 0.1)) mod(100%, 0.001px) round(down, 100%, 0.001px)").value();
  GridElement box(t, {.base = {.preferred_size = {100, 20}}});
  const auto text = box.layout_grid({}).columns.resolved_css();
  if (text != "0.4px 0px 0px 0px 100px") throw std::runtime_error("lost decimal step boundary: " + text);
}
} // namespace

int main() {
  try {
    grammar();
    layout();
    zero_basis();
    decimal_intervals();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
