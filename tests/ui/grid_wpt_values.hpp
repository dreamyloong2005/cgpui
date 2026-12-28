#pragma once

#include "grid_wpt_boxes.hpp"
#include "grid_wpt_assignments.hpp"
#include "grid_wpt_cssom.hpp"
#include "grid_wpt_detached.hpp"
#include "grid_wpt_relayout.hpp"
#include "grid_wpt_zoom.hpp"
#include "grid_wpt_hit.hpp"
#include "grid_wpt_font_metrics.hpp"

namespace grid_wpt {

inline std::string longhands(const Request& r) {
  std::string out;
  for (auto key : {"column-gap", "fit-tolerance", "grid-auto-columns", "grid-auto-flow",
                   "grid-auto-rows", "grid-column-end", "grid-column-start",
                   "grid-lanes-direction", "grid-lanes-pack", "grid-row-end", "grid-row-start",
                   "grid-template-areas", "grid-template-columns", "grid-template-rows",
                   "row-gap"}) {
    if (r.context.profile == cgpui::GridCssProfile::grid &&
        (std::string_view(key).starts_with("grid-lanes-") || std::string_view(key) == "fit-tolerance"))
      continue;
    if (checked(cgpui::grid_css_value(r.css, key, r.context)).empty()) continue;
    if (!out.empty()) out += ' ';
    out += key;
  }
  return out;
}

inline bool is_item(const std::string& property) {
  return property == "grid-area" || property.starts_with("grid-column") ||
         property.starts_with("grid-row");
}

inline std::string animation(const Request& r) {
  using namespace cgpui;
  std::string css;
  if (is_item(r.property)) {
    const auto a = checked(parse_grid_placement(r.css, r.context));
    const auto b = checked(parse_grid_placement(r.to, r.context));
    css = serialize_grid_css(interpolate_grid_placement(a, b, r.progress));
  } else {
    auto a = checked(parse_grid_template(r.css, r.context));
    auto b = checked(parse_grid_template(r.to, r.context));
    if (r.add_from || r.add_to) {
      const auto base = checked(parse_grid_template(r.underlying, r.context));
      if (r.add_from) a = add_grid(base, a);
      if (r.add_to) b = add_grid(base, b);
    }
    css = serialize_grid_css(interpolate_grid(a, b, r.progress));
  }
  return checked(grid_css_value(css, r.property, r.context, true));
}

inline std::string evaluate(const Request& r) {
  using namespace cgpui;
  if (r.kind == "assigned") return assigned(r);
  if (r.kind == "relayout") return relayout(r);
  if (r.kind == "zoomed") return zoomed_tracks(r);
  if (r.kind == "hit") return grid_hit(r);
  if (r.kind == "font-line-metrics") return font_line_metrics(r);
  if (r.kind == "property") return grid_css_value("", r.property) ? "present" : "missing";
  if (r.kind == "item-minimum") return item_minimum(r);
  if (r.kind == "detached") return detached_value(r);
  if (r.kind == "inheritance") {
    const GridCssRule tree[]{{r.underlying, r.context}, {r.css, r.context}};
    return checked(grid_computed_value(tree, r.property));
  }
  if (r.kind == "item-display") {
    if (r.property != "display" || checked(grid_css_value(r.underlying, "display")).empty())
      throw std::runtime_error("missing parent grid display");
    return checked(grid_item_display(r.css));
  }
  if (r.kind == "retained") {
    if (r.underlying != "specified") throw std::runtime_error("expected a style getter");
    return assigned(r).empty() ? "empty" : "nonempty";
  }
  if (r.kind == "longhands") return longhands(r);
  if (r.kind == "cssom") return cssom_trace(r, longhands);
  if (r.kind == "contains") return checked(grid_css_text(r.css, r.context));
  if (r.kind == "resolved" && !r.underlying.empty()) return inherited_tracks(r);
  if (r.kind == "stress") {
    std::string source = r.property + ":";
    const auto count = r.boxes.front().get("repeat_count");
    if (count != 100000) throw std::runtime_error("unexpected stress count");
    for (int i = 0; i < 100000; ++i)
      source += " repeat(1000, " + std::to_string(i) + "px)";
    (void)parse_grid_template(source, r.context);
    return "no crash";
  }
  if (r.kind == "valid" || r.kind == "invalid") {
    const auto check = [&](const auto& result) -> std::string {
      if (r.kind == "valid") {
        if (!result) throw std::runtime_error(result.error().message);
        return "accepted";
      }
      if (result) throw std::runtime_error("accepted invalid value");
      return checked(grid_css_value("", r.property, r.context, true));
    };
    if (is_item(r.property)) return check(parse_grid_placement(r.css, r.context));
    return check(parse_grid_template(r.css, r.context));
  }
  if (r.kind == "animation") return animation(r);
  if (r.kind == "geometry" || r.kind == "reftest" || r.kind == "crash") {
    auto result = layout(r, r.css);
    return r.kind == "crash" ? "no crash" : result;
  }
  const auto query = [&](const std::string& css) {
    if (r.kind == "resolved") return layout(r, css);
    if (r.kind != "computed" && r.kind != "specified")
      throw std::runtime_error("unknown operation");
    return style_read(r, css, r.kind == "computed");
  };
  const auto value = query(r.css);
  if (r.roundtrip && (r.kind == "specified" || r.css != r.property + ":" + value)) {
    const auto second = query(r.property + ":" + value);
    if (value != second)
      throw std::runtime_error("round-trip changed '" + value + "' to '" + second + "'");
  }
  return value;
}

} // namespace grid_wpt
