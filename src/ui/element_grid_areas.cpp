#include "element_grid_subgrid_internal.hpp"
#include "grid_area_cells_internal.hpp"

#include <algorithm>
#include <map>
#include <string_view>

namespace cgpui {
namespace {

struct Area {
  std::size_t left, top, right, bottom, cells;
};

struct Areas {
  std::size_t columns = 0;
  std::map<std::string, Area> rectangles;

  bool parse(const std::vector<std::string>& rows) {
    // §7.3 validates the entire authored rectangle, including cells
    // outside the UA's limited grid. Only layout uses the track bound.
    for (std::size_t y = 0; y < rows.size(); ++y) {
      std::string_view line = rows[y];
      std::size_t x = 0;
      while (!line.empty()) {
        const auto cell = grid_css::next_area_cell(line);
        if (!cell) return false;
        if (cell->empty()) break;
        ++x;
        if (*cell == ".") continue;
        auto& a = rectangles.try_emplace(std::string(*cell),
            Area{x - 1, y, x, y + 1, 0}).first->second;
        a.left = std::min(a.left, x - 1);
        a.right = std::max(a.right, x);
        a.bottom = y + 1;
        ++a.cells;
      }
      if (!x || (columns && columns != x)) return false;
      columns = x;
    }
    for (const auto& [name, a] : rectangles) {
      const auto width = a.right - a.left;
      if (a.cells % width || a.cells / width != a.bottom - a.top) return false;
    }
    return true;
  }
};

void extend(grid_detail::AxisSpec& axis, std::size_t authored) {
  const int count = static_cast<int>(std::min<std::size_t>(grid_detail::track_limit, authored));
  if (axis.inherited || axis.count() >= count) return;
  const int first = axis.count();
  axis.area_tracks = count - first;
  for (int i = first; i < count; ++i) {
    axis.tracks.push_back(axis.implicit.empty() ? GridTrack::auto_size()
        : axis.implicit[(i - first) % axis.implicit.size()]);
  }
  axis.names.resize(count + 1);
  axis.auto_fit.resize(count);
}

grid_detail::Range area_range(std::size_t start, std::size_t end, int count) {
  if (start >= static_cast<std::size_t>(count)) return {};
  end = std::min<std::size_t>(end, count);
  return {static_cast<int>(start), static_cast<int>(end - start)};
}

} // namespace

bool valid_grid_areas(const std::vector<std::string>& rows) {
  return Areas{}.parse(rows);
}

void grid_detail::add_areas(Spec& spec, const std::vector<std::string>& rows) {
  Areas areas;
  if (!areas.parse(rows)) return;
  extend(spec.columns, areas.columns);
  extend(spec.rows, rows.size());
  for (const auto& [name, a] : areas.rectangles) {
    // §7.3.2 and §9: clipping the local template to the shared columns
    // must not discard its row line names (and vice versa).
    const auto x = area_range(a.left, a.right, spec.columns.count());
    const auto y = area_range(a.top, a.bottom, spec.rows.count());
    if (x.definite() || y.definite()) register_area(spec, {name, x, y});
  }
}

} // namespace cgpui
