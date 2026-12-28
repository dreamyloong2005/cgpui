#pragma once

#include "grid_wpt_boxes.hpp"

namespace grid_wpt {

// §7.2.6.1: preserve the non-Grid display across both CSSOM assignments.
inline std::string style_read(const Request& r, const std::string& css, bool computed) {
  using namespace cgpui;
  if (computed && !r.boxes.empty() && !r.boxes.front().css.empty() &&
      (r.property == "grid-template-columns" || r.property == "grid-template-rows")) {
    const auto source = r.boxes.front().css + ";" + css;
    const auto display = checked(grid_css_value(source, "display", r.context, true));
    if (display.ends_with("grid") || display.ends_with("grid-lanes"))
      throw std::runtime_error("Grid target requires used tracks");
    return checked(grid_css_value(source, r.property, r.context, true));
  }
  return checked(grid_css_value(css, r.property, r.context, computed));
}

// CSSStyleDeclaration setters do not erase the previous declaration on
// invalid input. Replay writes in source order using the native parser,
// independently of the WPT expected strings. The static adapter removes
// history for the affected longhand when it sees an explicit clear.
inline std::string assigned(const Request& r) {
  using namespace cgpui;
  std::istringstream writes(r.to);
  std::map<std::string, std::string> values;
  std::string declaration;
  while (std::getline(writes, declaration, '\x1e')) {
    const auto split = declaration.find(':');
    const auto key = declaration.substr(0, split);
    if ((key != "grid-template-columns" && key != "grid-template-rows" &&
         key != "grid-template-areas") || split == std::string::npos ||
        split + 1 == declaration.size() || declaration.find_first_of(";!") != std::string::npos)
      throw std::runtime_error("bad track assignment");
    if (parse_grid_template(declaration, r.context)) values[key] = declaration;
  }
  std::string css = r.underlying == "specified" ? "" : r.css;
  for (const auto& [name, write] : values) {
    if (!css.empty()) css += ';';
    css += write;
  }
  if (r.underlying == "resolved") {
    auto request = r;
    request.kind = "resolved";
    return layout(request, css);
  }
  if (r.underlying != "specified" && r.underlying != "computed")
    throw std::runtime_error("unknown assigned value mode");
  return checked(grid_css_value(css, r.property, r.context, r.underlying == "computed"));
}

inline std::string inherited_tracks(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  Style s;
  s.preferred_size = {b.get("parent_width"), b.get("parent_height")};
  const GridElement parent(checked(parse_grid_template(r.underlying, r.context)), {.base = s});
  const auto tracks = parent.layout_grid({});
  auto nested = r;
  nested.boxes.front().values["width"] = tracks.columns.sizes.at(0);
  nested.boxes.front().values["height"] = tracks.rows.sizes.at(0);
  const GridCssRule tree[]{{r.underlying, r.context}, {r.css, r.context}};
  std::string css;
  for (std::string key : {"grid-template-columns", "grid-template-rows"}) {
    if (checked(grid_css_value(r.css, key, r.context)) != "inherit")
      throw std::runtime_error("not an inherited track list");
    css += key + ":" + checked(grid_computed_value(tree, key)) + ";";
  }
  return layout(nested, css);
}

} // namespace grid_wpt
