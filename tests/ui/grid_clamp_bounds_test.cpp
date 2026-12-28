#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void values(std::string_view property, std::string_view input, std::string_view specified,
            std::string_view computed) {
  const auto css = std::string(property) + ":" + std::string(input);
  const auto text = grid_css_value(css, property);
  if (!text || *text != specified || grid_css_value(grid_css_text(css).value(), property).value() != specified ||
      grid_css_value(css, property, {}, true).value() != computed ||
      grid_css_value(grid_css_text(css).value(), property, {}, true).value() != computed)
    throw std::runtime_error(css + ": " + (text ? *text : text.error().message));
}

void grammar() {
  values("grid-auto-columns", "CLAMP(NONE, 1em, 50%)", "min(1em, 50%)", "min(16px, 50%)");
  values("grid-auto-columns", "clamp(none, 2px, 50%)", "min(2px, 50%)", "min(2px, 50%)");
  values("grid-auto-rows", "clamp(10%, 2px, none)", "max(10%, 2px)", "max(10%, 2px)");
  values("column-gap", "clamp(none, 5% + 2em, none)", "calc(5% + 2em)", "calc(5% + 32px)");
  values("margin-top", "clamp(none, -4px, none)", "calc(-4px)", "-4px");
  values("grid-auto-rows", "clamp(none, -4px, none)", "calc(-4px)", "0px");
  values("grid-row", "clamp(none, 5, 2)", "calc(2)", "2");
  values("grid-template-rows", "repeat(clamp(2, 1, none), 5px)", "repeat(calc(2), 5px)", "repeat(2, 5px)");
  values("grid-auto-columns", "clamp(8px, 2px, 4px)", "calc(8px)", "8px");
  values("grid-auto-columns", "clamp(none, clamp(1em, 2px, none), 9px)", "min(max(1em, 2px), 9px)", "9px");
  // Removing a bound must preserve unresolved units when reparsed as min/max.
  values("grid-auto-columns", "clamp(none, 40%, 10%)", "min(40%, 10%)", "10%");
  values("grid-auto-columns", "clamp(2em, 1em, none)", "max(2em, 1em)", "32px");
  values("grid-auto-columns", "clamp(none, 1in, 90px)", "calc(90px)", "90px");
  values("grid-auto-columns", "min(1em + 10%) max(3%)", "calc(10% + 1em) calc(3%)", "calc(10% + 16px) 3%");
  values("grid-auto-columns", "max(1in, 100px) min(1in, 100px)", "calc(100px) calc(96px)", "100px 96px");
  for (auto invalid : {"clamp(none, none, none)", "clamp(1px, none, 2px)", "clamp(none, 1px)",
                       "clamp(none, 1px, none, 2px)", "clamp(none + 2px, 3px, none)",
                       "clamp(1px, 2px, none + 1px)", "clamp(none, 1, 3px)", "clamp(1px, 2, none)",
                       "clamp(none, 1fr, none)", "clamp(none, calc(none), none)", "max(none, 1px)"}) {
    const auto css = std::string("grid-auto-rows:") + invalid;
    if (parse_grid_template(css) || grid_css_text(css)) throw std::runtime_error("accepted " + css);
  }
}

void layout() {
  const auto spec = parse_grid_template(
      "grid-template-columns:clamp(none, 50%, 40px) clamp(20px, 25%, none) clamp(none, 10% + 2px, none);"
      "column-gap:clamp(none, 10%, 8px)").value();
  const auto check = [](const GridTemplate& t, float width, std::string_view sizes, float gap) {
    GridElement box(t, {.base = {.preferred_size = {width, 100}}});
    const auto tracks = box.layout_grid({}).columns;
    if (tracks.resolved_css() != sizes || tracks.offsets.at(1) - tracks.sizes.front() != gap)
      throw std::runtime_error("unexpected tracks or gap: " + tracks.resolved_css());
  };
  for (const auto& t : {spec, parse_grid_template(serialize_grid_css(spec)).value()}) {
    check(t, 40, "20px 20px 6px", 4);
    check(t, 200, "40px 50px 22px", 8);
    check(zoom_grid_template(t, 2).value(), 400, "80px 100px 44px", 16);
  }
  const auto item = parse_grid_placement("width:clamp(20px, 25%, none)").value();
  const auto& limit = item.limits.width.value();
  if (!limit.has_percentage() || limit.resolve(40) != 20 || limit.resolve(200) != 50)
    throw std::runtime_error("typed item lost its percentage basis");
}
} // namespace

int main() {
  try {
    grammar();
    layout();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
