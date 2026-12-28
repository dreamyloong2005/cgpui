#include "element_grid_subgrid_internal.hpp"

#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

std::size_t automatic_span(const GridLineNames& names, std::span<const GridRepeat> groups) {
  const auto lines = fixed_line_count(names, groups);
  return lines > 1 ? lines - 1 : 1;
}

} // namespace

int line_span(const GridLineNames& names, std::span<const GridRepeat> groups) {
  return static_cast<int>(std::min<std::size_t>(axis_limit, automatic_span(names, groups)));
}

std::pair<Range, Range> resolve_item(const Element& child, const Spec& spec) {
  const auto& p = child.grid_placement();
  std::size_t columns = 1, rows = 1;
  if (auto* grid = dynamic_cast<const GridElement*>(unwrap(&child))) {
    const auto& t = grid->grid_template();
    if (!t.containment.independent() && (t.subgrid_columns || t.subgrid_rows)) {
      // Grid §8: only the local <line-name-list> supplies an automatic
      // span. Local areas are clipped to the inherited tracks once the
      // parent places this item; they cannot enlarge that placement.
      if (t.subgrid_columns)
        columns = automatic_span(t.column_names, t.column_repeats);
      if (t.subgrid_rows)
        rows = automatic_span(t.row_names, t.row_repeats);
      if ((t.writing_mode == GridWritingMode::horizontal_tb) != spec.horizontal)
        std::swap(columns, rows);
    }
  }
  return {resolve(p.column, spec.columns, p.area, false, columns),
          resolve(p.row, spec.rows, p.area, false, rows)};
}

} // namespace cgpui::grid_detail
