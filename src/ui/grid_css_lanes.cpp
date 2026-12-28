#include "grid_css_value_internal.hpp"

namespace cgpui::grid_css {
using D = GridLaneDirection;

void resolve_display(Container& c, GridCssContext context) {
  auto& g = c.grid;
  if (c.lanes_display.value_or(false)) {
    if (!g.lanes) g.lanes.emplace();
    g.lanes->display = c.inline_display ? GridLaneDisplay::inline_level : GridLaneDisplay::block;
    g.lanes->em = context.em;
  } else if (!c.lanes_display.value_or(context.profile == GridCssProfile::lanes)) {
    suppress_intrinsic_repeat(g.rows, g.row_names, g.row_repeats);
    suppress_intrinsic_repeat(g.columns, g.column_names, g.column_repeats);
  }
  if (c.inline_display && g.inline_sizing == GridInlineSizing::automatic)
    g.inline_sizing = GridInlineSizing::inline_grid;
}

std::string lane_direction_text(const GridLaneStyle& style, bool track_first) {
  std::string text = style.direction == D::row ? "row" :
                     style.direction == D::column ? "column" : "normal";
  if (style.track_reverse && track_first) text += " track-reverse";
  if (style.fill_reverse) text += " fill-reverse";
  if (style.track_reverse && !track_first) text += " track-reverse";
  return text;
}

std::string parse_lane_direction(Cursor& in, GridLaneStyle& style, bool computed) {
  style.track_reverse = style.fill_reverse = false;
  if (in.take("normal")) {
    style.direction = D::normal;
    return "normal";
  }
  if (in.take("row")) style.direction = D::row;
  else if (in.take("column")) style.direction = D::column;
  else in.fail("expected grid-lanes direction");
  const bool first = in.take("track-reverse");
  style.fill_reverse = in.take("fill-reverse");
  style.track_reverse = first || in.take("track-reverse");
  return lane_direction_text(style, !computed && first);
}

void lane_property(std::string_view name, Cursor& in, GridTemplate& grid, Values* out) {
  if (in.context.profile == GridCssProfile::grid) in.fail("expected Level 3 profile");
  if (!grid.lanes) grid.lanes.emplace();
  auto& style = *grid.lanes;
  style.em = in.context.em;
  if (name == "grid-lanes") return lane_shorthand(in, grid, out);
  if (name == "grid-lanes-direction") {
    const auto text = parse_lane_direction(in, style, out && out->computed);
    if (out) out->set(lane_direction, in, text);
  } else if (name == "grid-lanes-pack") {
    style.dense = in.take("dense");
    if (!style.dense && !in.take("normal")) in.fail("expected normal or dense");
    if (out) out->set(lane_pack, in, style.dense ? "dense" : "normal");
  } else {
    style.infinite = in.take("infinite");
    const bool keyword = style.infinite || in.take("normal");
    auto source = in;
    style.tolerance = keyword ? Track::auto_size() : length(in);
    if (out) out->set(fit_tolerance, in, keyword ? (style.infinite ? "infinite" : "normal")
                                               : value_size(source, out->computed));
  }
}

std::string lane_style_text(const GridLaneStyle& style) {
  std::string text = " grid-lanes-direction: " + lane_direction_text(style);
  text += style.dense ? "; grid-lanes-pack: dense;" : "; grid-lanes-pack: normal;";
  text += " fit-tolerance: ";
  text += style.infinite ? "infinite" : style.tolerance.kind == Track::Kind::automatic ?
          "normal" : size_text(style.tolerance);
  return text + ";";
}

} // namespace cgpui::grid_css
