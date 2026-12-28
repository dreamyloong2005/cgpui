#include "grid_css_value_internal.hpp"
#include "grid_area_cells_internal.hpp"

namespace cgpui::grid_css {
namespace {

std::string direction(GridAutoFlow value) {
  switch (value) {
    case GridAutoFlow::column: return "column";
    case GridAutoFlow::column_dense: return "column dense";
    case GridAutoFlow::row_dense: return "dense";
    default: return "row";
  }
}

bool auto_flow(Cursor& in) {
  const bool dense = in.take("dense");
  if (!in.take("auto-flow")) return false;
  if (!dense) in.take("dense");
  return true;
}

std::string explicit_grid(const Values& v) {
  const auto& r = v.get(rows);
  const auto& c = v.get(columns);
  if (v.get(areas) == "none") return r == "none" && c == "none" ? "none" : r + " / " + c;
  if (!v.explicit_columns || !v.explicit_rows ||
      v.row_sizes.size() != v.area_rows.size()) return {};
  std::string text;
  for (std::size_t i = 0; i < v.area_rows.size(); ++i) {
    join(text, v.row_lines[i]);
    join(text, v.area_rows[i]);
    if (v.row_sizes[i] != "auto") join(text, v.row_sizes[i]);
  }
  join(text, v.row_lines.back());
  if (c != "none") text += " / " + c;
  return text;
}

} // namespace

void area_value(const GridTemplate& grid, const Cursor& in, Values& out) {
  std::string value;
  out.area_rows.clear();
  for (std::string_view row : grid.areas) {
    out.area_rows.push_back(area_row_text(row));
    join(value, out.area_rows.back());
  }
  out.set(areas, in, value.empty() ? "none" : value);
}

void template_values(std::string_view name, Cursor& in, Values& out, const GridTemplate& grid) {
  const bool full = name == "grid";
  const bool shorthand = full || name == "grid-template";
  if (full || name == "grid-auto-flow") out.set(flow, in, direction(grid.flow));
  if (name == "grid-auto-flow") {
    while (!in.empty()) in.next();
    return;
  }
  if (shorthand || name == "grid-template-areas") area_value(grid, in, out);
  if (name == "grid-template-areas") {
    while (!in.empty()) in.next();
    return;
  }
  if (!shorthand) {
    if (name == "grid-template-rows") return axis_value(in, out, rows);
    if (name == "grid-template-columns") return axis_value(in, out, columns);
    return axis_value(in, out, name == "grid-auto-rows" ? auto_rows : auto_columns);
  }
  if (full) {
    out.set(auto_rows, in, "auto");
    out.set(auto_columns, in, "auto");
  }
  if (full && auto_flow(in)) {
    out.set(rows, in, "none");
    out.row_sizes.clear();
    out.row_lines.clear();
    out.explicit_rows = true;
    axis_value(in, out, auto_rows);
  } else {
    axis_value(in, out, rows, !grid.areas.empty());
  }
  if (!in.accept('/')) {
    out.set(columns, in, "none");
    out.explicit_columns = true;
  } else if (full && auto_flow(in)) {
    out.set(columns, in, "none");
    out.explicit_columns = true;
    axis_value(in, out, auto_columns);
  } else {
    axis_value(in, out, columns);
  }
}

std::string template_text(const Values& v, bool full) {
  const auto& direction = v.get(flow);
  if (!full || (direction == "row" && v.get(auto_rows) == "auto" && v.get(auto_columns) == "auto"))
    return explicit_grid(v);
  if (v.get(areas) != "none") return {};
  const bool column = direction.starts_with("column");
  if (v.get(column ? columns : rows) != "none" ||
      v.get(column ? auto_rows : auto_columns) != "auto") return {};
  std::string implicit = "auto-flow";
  if (direction.ends_with("dense")) implicit += " dense";
  const auto& sizes = v.get(column ? auto_columns : auto_rows);
  if (sizes != "auto") implicit += " " + sizes;
  return column ? v.get(rows) + " / " + implicit : implicit + " / " + v.get(columns);
}

} // namespace cgpui::grid_css
