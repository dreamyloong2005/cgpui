#include "grid_css_internal.hpp"
#include "grid_css_overflow_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui::grid_css {
namespace {

GridAutoFlow flow(Cursor& in) {
  const bool first = in.take("dense");
  const bool column = in.take("column");
  if (!column && !in.take("row") && !first) in.fail("expected auto flow direction");
  const bool dense = first || in.take("dense");
  if (column) return dense ? GridAutoFlow::column_dense : GridAutoFlow::column;
  return dense ? GridAutoFlow::row_dense : GridAutoFlow::row;
}

void gap(Cursor& in, GridTemplate& grid, bool row, bool column) {
  const auto size = [&] { return in.take("normal") ? Track::auto_size() : length(in); };
  const auto first = size();
  const auto second = row && column && !in.empty() ? size() : first;
  auto store = [](Track value, auto& px, auto& percent, GridCalculation& calculation) {
    calculation = value.calculation;
    px.reset();
    percent.reset();
    if (value.kind == Track::Kind::pixels) px = value.value;
    if (value.kind == Track::Kind::percentage) {
      percent = value.value;
      if (value.offset != 0) px = value.offset;
    }
  };
  if (row) store(first, grid.row_gap, grid.row_gap_percent, grid.row_gap_calculation);
  if (column) store(second, grid.column_gap, grid.column_gap_percent, grid.column_gap_calculation);
}

void areas(Cursor& in, GridTemplate& g, bool shorthand) {
  g.areas.clear();
  if (!shorthand && in.take("none")) return;
  if (shorthand) g.row_names.emplace_back();
  do {
    if (shorthand && in.accept('[')) names(in, g.row_names.back());
    if (!in.at(Kind::string)) in.fail("expected a quoted grid area row");
    g.areas.push_back(in.next().text);
    if (shorthand) {
      const bool implicit = in.empty() || in.at(Kind::symbol) || in.at(Kind::string);
      g.rows.push_back(implicit ? Track::auto_size() : track_size(in));
      g.row_names.emplace_back();
      if (in.accept('[')) names(in, g.row_names.back());
    }
  } while (!in.empty() && (!in.at(Kind::symbol) || in.peek().text != "/"));
  if (!valid_grid_areas(g.areas)) in.fail("invalid area tokens, width or nonrectangular area");
  if (shorthand && in.accept('/')) track_list(in, g, true, true);
}

bool auto_flow(Cursor& in, GridTemplate& g, bool columns) {
  if (!(in.is("dense") || in.is("auto-flow"))) return false;
  const bool first = in.take("dense");
  if (!in.take("auto-flow")) in.fail("expected auto-flow");
  const bool dense = first || in.take("dense");
  if (columns) g.flow = dense ? GridAutoFlow::column_dense : GridAutoFlow::column;
  else g.flow = dense ? GridAutoFlow::row_dense : GridAutoFlow::row;
  if (!in.empty() && !in.at(Kind::symbol))
    implicit_list(in, columns ? g.auto_columns : g.auto_rows);
  return true;
}

} // namespace

void template_value(Cursor& in, GridTemplate& g, bool shorthand) {
  g.rows.clear();
  g.columns.clear();
  g.row_names.clear();
  g.column_names.clear();
  g.row_repeats.clear();
  g.column_repeats.clear();
  g.subgrid_columns = g.subgrid_rows = false;
  g.areas.clear();
  if (shorthand) {
    g.flow = GridAutoFlow::row;
    g.auto_columns.clear();
    g.auto_rows.clear();
  }
  if (in.has_strings()) return areas(in, g, true);
  const bool implicit_rows = shorthand && auto_flow(in, g, false);
  if (!implicit_rows) {
    const bool none = in.is("none");
    track_list(in, g, false);
    if (none && in.empty()) return;
  }
  in.expect('/');
  if (shorthand && !implicit_rows && auto_flow(in, g, true)) return;
  track_list(in, g, true);
}

void container_property(std::string_view name, Cursor& in, Container& container) {
  auto& g = container.grid;
  if (name.starts_with("overflow")) return overflow_property(name, in, g.overflow);
  if (name == "contain" || name == "container-type") return containment(name, in, g.containment);
  if (name == "grid-lanes" || name == "grid-lanes-direction" || name == "grid-lanes-pack" ||
      name == "fit-tolerance") return lane_property(name, in, g, nullptr);
  if (name == "grid" || name == "grid-template") template_value(in, g, name == "grid");
  else if (name == "grid-template-rows") track_list(in, g, false);
  else if (name == "grid-template-columns") track_list(in, g, true);
  else if (name == "grid-template-areas") areas(in, g, false);
  else if (name == "grid-auto-columns") implicit_list(in, g.auto_columns);
  else if (name == "grid-auto-rows") implicit_list(in, g.auto_rows);
  else if (name == "grid-auto-flow") g.flow = flow(in);
  else if (name == "gap" || name == "grid-gap") gap(in, g, true, true);
  else if (name == "row-gap" || name == "grid-row-gap") gap(in, g, true, false);
  else if (name == "column-gap" || name == "grid-column-gap") gap(in, g, false, true);
  else if (name == "column-count") {
    // Grid §5.1: multicolumn counts do not establish tracks. The gap
    // longhand above is shared with Grid, so it must still take effect.
    if (!in.take("auto") && in.integer() < 1) in.fail("expected a positive column count");
  } else if (name == "column-width") {
    if (!in.take("auto") && length(in).kind != Track::Kind::pixels)
      in.fail("expected a column width without a percentage");
  } else if (name == "direction") {
    g.rtl = in.take("rtl");
    if (!g.rtl && !in.take("ltr")) in.fail("invalid direction");
  } else if (name == "writing-mode") {
    const auto mode = writing_mode_keyword(in.peek().text);
    if (!in.at(Kind::ident) || !mode) in.fail("unsupported writing mode");
    g.writing_mode = *mode;
    in.next();
  } else if (name == "text-orientation") {
    if (in.take("mixed")) g.text_orientation = GridTextOrientation::mixed;
    else if (in.take("upright")) g.text_orientation = GridTextOrientation::upright;
    else if (in.take("sideways")) g.text_orientation = GridTextOrientation::sideways;
    else in.fail("expected a text orientation");
  } else if (name.ends_with("-size")) {
    container_size(name, in, g);
  } else if (name == "display") {
    const bool draft = in.context.profile != GridCssProfile::grid;
    const bool inline_lanes = draft && in.take("inline-grid-lanes");
    container.lanes_display = inline_lanes;
    if (inline_lanes || in.take("inline-grid")) {
      container.inline_display = true;
    } else {
      const auto inner = [&] {
        if (in.take("grid")) return true;
        if (!draft || !in.take("grid-lanes")) return false;
        container.lanes_display = true;
        return true;
      };
      const bool inner_first = inner();
      container.inline_display = in.take("inline");
      if (!container.inline_display) in.take("block");
      if (!inner_first && !inner()) in.fail("expected a grid display");
    }
  } else if (name.ends_with("-content")) distribution(name, in, g);
  else alignment(name, in, g);
}

} // namespace cgpui::grid_css
