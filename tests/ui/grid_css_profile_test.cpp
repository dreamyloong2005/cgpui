#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_layout.hpp"
#include "cgpui/ui/grid_display.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext lanes{.em = 10, .profile = GridCssProfile::lanes};
constexpr GridCssContext other{.em = 10, .profile = GridCssProfile::non_lanes};

void intrinsic() {
  for (std::string prop : {"grid-template-columns", "grid-template-rows"}) {
    for (std::string sizes : {"auto", "min-content max-content", "minmax(auto, max-content)",
                              "fit-content(200px)", "[a] auto 100px [b]", "minmax(2px, 5fr) auto",
                              "minmax(min-content, min-content)", "1fr"}) {
      for (std::string type : {"auto-fit", "auto-fill"}) {
        const auto value = "[one] 1px repeat(" + type + ", " + sizes + ") [two] 30%";
        const auto css = prop + ":" + value;
        if (parse_grid_template(css) || grid_css_value(css, prop) ||
            !parse_grid_template(css, lanes) || !parse_grid_template(css, other) ||
            grid_css_value(css, prop, lanes).value() != value ||
            grid_css_value(css, prop, other).value() != value ||
            grid_css_value(css, prop, lanes, true).value() != value ||
            grid_css_value(css, prop, other, true).value() != "none")
          throw std::runtime_error(css);
      }
    }
  }
}

void cascade() {
  const std::string css = "grid-template: [a] repeat(auto-fit, fit-content(3em)) / 5em";
  const auto grid = parse_grid_template(css, lanes).value();
  const auto block = parse_grid_template(css, other).value();
  if (grid.row_repeats.size() != 1 || grid.row_repeats[0].tracks[0].value != 30 ||
      !block.row_repeats.empty() || !block.row_names.empty() || !block.rows.empty() ||
      block.columns.size() != 1 || block.columns[0].value != 50)
    throw std::runtime_error("unexpected profile-specific axis model");
  if (GridLayout{}.resolved_template_css(grid).value() !=
      "[a] repeat(auto-fit, fit-content(30px)) / 50px")
    throw std::runtime_error("resolved shorthand rejected a typed Level 3 template");
  const auto get = [](std::string_view rule, GridCssContext profile) {
    return grid_css_value(rule, "grid-template", profile, true).value();
  };
  if (get(css, lanes) != "[a] repeat(auto-fit, fit-content(30px)) / 50px" ||
      get(css, other) != "none / 50px" ||
      get(css + ";grid-template-rows:4px", other) != "4px / 50px" ||
      get(css + "!important;grid-template-rows:4px", other) != "none / 50px" ||
      get("grid-template:repeat(3,auto)/repeat(auto-fit,minmax(2em,1fr))", other) !=
          "repeat(3, auto) / repeat(auto-fit, minmax(20px, 1fr))" ||
      get("grid-template:subgrid repeat(auto-fill, [a])/auto", other) !=
          "subgrid repeat(auto-fill, [a]) / auto")
    throw std::runtime_error("profile affected unrelated tracks or precedence");
  const GridCssRule path[]{{css, lanes}, {"grid-template:inherit", other}};
  if (grid_computed_value(path, "grid-template").value() != "none / 50px")
    throw std::runtime_error("profile applied before inheritance");
}

void lane_properties() {
  const auto source = R"(grid-lanes:row track-reverse fill-reverse "a b b" [row] 2em 1fr;
                          grid-lanes-pack:dense; fit-tolerance:calc(10% + 1em))";
  auto grid = parse_grid_template(source, lanes).value();
  const auto serialized = serialize_grid_css(grid);
  auto copy = parse_grid_template(serialized, lanes).value();
  if (!copy.lanes || copy.lanes->direction != GridLaneDirection::row ||
      !copy.lanes->dense || !copy.lanes->track_reverse || !copy.lanes->fill_reverse ||
      copy.rows.size() != 2 || copy.areas != std::vector<std::string>{"a", "b", "b"} ||
      copy.lanes->tolerance.value != 10 || copy.lanes->tolerance.offset != 10)
    throw std::runtime_error("lane style roundtrip");
  if (grid_css_value(source, "grid-lanes", lanes).value() !=
          R"("a b b" [row] 2em 1fr row track-reverse fill-reverse)" ||
      grid_css_value(source, "grid-lanes", lanes, true).value() !=
          R"("a b b" [row] 20px 1fr row fill-reverse track-reverse)" ||
      grid_css_value(source, "fit-tolerance", lanes, true).value() != "calc(10% + 10px)" ||
      grid_css_value("", "grid-lanes") || parse_grid_template(source))
    throw std::runtime_error("lane specified and computed values");
  const auto both = grid_css_text("grid-lanes:column 5px; grid-template-rows:10px", lanes).value();
  if (grid_css_value(both, "grid-template-rows", lanes).value() != "10px")
    throw std::runtime_error("lane cssText lost stacking axis");
  for (const char* invalid : {"grid-lanes:row normal", "grid-lanes:1fr row 2fr",
                               "grid-lanes:1fr \"a\" \"b\"", "grid-lanes:[]",
                               "grid-lanes-pack:auto", "fit-tolerance:-1px"})
    if (parse_grid_template(invalid, lanes)) throw std::runtime_error(invalid);
}

void invalid() {
  for (const auto context : {lanes, other}) {
    for (std::string tracks : {"auto repeat(auto-fill, auto)", "repeat(auto-fill, 10px) 1fr",
                               "repeat(2, min-content) repeat(auto-fit, auto)",
                               "repeat(auto-fill, auto) repeat(auto-fit, min-content)",
                               "repeat(auto-fit, minmax(1fr, auto))", "repeat(auto-fit,)",
                               "repeat(auto-fit, repeat(2, auto))", "subgrid repeat(auto-fit, [a])"}) {
      const auto css = "grid-template-columns:" + tracks;
      if (parse_grid_template(css, context) || grid_css_value(css, "grid-template-columns", context))
        throw std::runtime_error("unexpected Level 3 acceptance: " + css);
    }
  }
}

void display_context() {
  for (const auto* display : {"inline grid-lanes", "grid-lanes inline", "inline-grid-lanes"}) {
    const auto css = std::string("display:") + display + ";grid-template-rows:repeat(auto-fill,auto)";
    const auto value = parse_grid_template(css, other).value();
    if (!value.lanes || value.lanes->em != other.em ||
        value.lanes->display != GridLaneDisplay::inline_level ||
        value.inline_sizing != GridSizing::inline_grid || value.row_repeats.empty() ||
        grid_css_value(css, "display", other).value() != "inline-grid-lanes" ||
        grid_css_value(serialize_grid_css(value), "display", other, true).value() != "inline-grid-lanes" ||
        grid_css_value(css, "grid-template-rows", other, true).value() != "repeat(auto-fill, auto)" ||
        grid_item_display(std::string("display:") + display).value() != "grid-lanes")
      throw std::runtime_error("inline lanes display cascade");
  }
  const auto css = "display:grid!important;display:grid-lanes;grid-template-columns:repeat(auto-fit,auto)";
  if (!parse_grid_template(css, lanes)->column_repeats.empty() ||
      grid_css_value(css, "grid-template-columns", lanes, true).value() != "none" ||
      parse_grid_template("display:inline-grid-lanes") ||
      parse_grid_template("display:grid-lanes grid", lanes) ||
      grid_css_value("display:block grid-lanes", "display", lanes).value() != "grid-lanes")
    throw std::runtime_error("Grid Lanes display precedence or grammar");
}
} // namespace

int main() {
  try {
    intrinsic();
    cascade();
    lane_properties();
    display_context();
    invalid();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
