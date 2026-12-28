#include "grid_css_value_internal.hpp"
#include "grid_area_cells_internal.hpp"

namespace cgpui::grid_css {
namespace {

bool direction(const Token& t) {
  return t.kind == Kind::ident &&
      (equal(t.text, "row") || equal(t.text, "column") || equal(t.text, "normal"));
}

// The direction, area string and track list may occur in any order. A
// direction-looking token inside a line-name list is not a separator.
std::span<const Token> track_tokens(Cursor& in) {
  const auto source = in.remaining();
  int depth = 0;
  while (!in.empty()) {
    const auto& token = in.peek();
    if (!depth && (direction(token) || token.kind == Kind::string)) break;
    if (token.kind == Kind::function || in.accept('[')) {
      ++depth;
      if (token.kind == Kind::function) in.next();
    } else {
      if (in.at(Kind::symbol) && (token.text == "]" || token.text == ")")) --depth;
      in.next();
    }
  }
  return source.first(source.size() - in.remaining().size());
}

void reset(GridTemplate& grid, Cursor& in, Values* out) {
  grid.rows.clear();
  grid.row_names.clear();
  grid.row_repeats.clear();
  grid.columns.clear();
  grid.column_names.clear();
  grid.column_repeats.clear();
  grid.subgrid_columns = grid.subgrid_rows = false;
  grid.areas.clear();
  if (!out) return;
  out->row_sizes.clear();
  out->row_lines.clear();
  out->explicit_rows = out->explicit_columns = true;
  out->set(rows, in, "none");
  out->set(columns, in, "none");
}

} // namespace

void lane_shorthand(Cursor& in, GridTemplate& grid, Values* out) {
  reset(grid, in, out);
  auto& style = *grid.lanes;
  style.direction = GridLaneDirection::column;
  style.fill_reverse = style.track_reverse = false;
  std::string dir;
  std::span<const Token> list;
  while (!in.empty()) {
    if (direction(in.peek())) {
      if (!dir.empty()) in.fail("multiple lane directions");
      dir = parse_lane_direction(in, style, out && out->computed);
    } else if (in.at(Kind::string)) {
      if (!grid.areas.empty()) in.fail("expected a single lane area string");
      grid.areas.push_back(in.next().text);
      if (!valid_grid_areas(grid.areas)) in.fail("invalid lane area names");
    } else {
      if (!list.empty()) in.fail("multiple lane track lists");
      list = track_tokens(in);
    }
  }
  const bool cols = style.direction != GridLaneDirection::row;
  if (!grid.areas.empty() && !cols) {
    const auto source = std::move(grid.areas.front());
    std::string_view row = source;
    grid.areas.clear();
    while (!row.empty()) {
      const auto cell = next_area_cell(row);
      if (!cell) in.fail("invalid lane area name");
      if (!cell->empty()) grid.areas.emplace_back(*cell);
    }
  }
  if (out) {
    area_value(grid, in, *out);
    out->set(lane_direction, in, dir.empty() ? "column" : dir);
  }
  if (list.empty()) return;
  Cursor tracks(list, list.back().offset, in.context);
  tracks.order = in.order;
  tracks.important = in.important;
  auto source = tracks;
  track_list(tracks, grid, cols);
  tracks.finish();
  if (!out) return;
  const Field field = cols ? columns : rows;
  axis_value(source, *out, field);
  source.finish();
  if (out->computed)
    out->fields[field].intrinsic_repeat = intrinsic_repeat(cols ? grid.column_repeats : grid.row_repeats);
}

std::string lanes_text(const Values& v) {
  const auto& dir = v.get(lane_direction);
  const bool row = dir.starts_with("row");
  std::string text;
  if (v.get(areas) != "none") {
    if (row) {
      std::string names;
      for (const auto& s : v.area_rows) {
        if (s.find(' ') != s.npos) return {};
        join(names, s.substr(1, s.size() - 2));
      }
      text = escape(names, true);
    } else {
      if (v.area_rows.size() != 1) return {};
      text = v.area_rows.front();
    }
  }
  const auto& list = v.get(row ? rows : columns);
  if (list != "none") join(text, list);
  join(text, dir);
  return text;
}

} // namespace cgpui::grid_css
