#include "element_grid_subgrid_internal.hpp"
#include "element_grid_occupancy_internal.hpp"

#include <algorithm>
#include <map>

namespace cgpui::grid_detail {
namespace {

void clamp(Range& range, int count) {
  const int end = std::min(range.end(), count);
  range.start = std::min(range.start, count - 1);
  range.span = std::max(1, end - range.start);
}

void auto_flow(Plan& plan, bool dense, int max_columns, int max_rows, int row_limit) {
  Occupancy occupied;
  for (const auto& item : plan.items) {
    if (item.columns.definite() && item.rows.definite()) occupied.add(item);
  }

  // Reserve items locked to rows, maintaining a separate cursor per row.
  std::map<int, int> cursors;
  for (auto& item : plan.items) {
    if (!item.rows.definite() || item.columns.definite()) continue;
    auto& cursor = cursors[item.rows.start];
    item.columns.start = dense ? 0 : cursor;
    while (item.columns.start < max_columns) {
      const int next = occupied.next(item).column;
      if (next == item.columns.start) break;
      item.columns.start = next;
    }
    // §§5.4, 8.5: this placement is now definite. Even a wholly
    // outlying item occupies the last track in every row it spans.
    clamp(item.columns, max_columns);
    cursor = item.columns.end();
    plan.columns = std::max(plan.columns, cursor);
    occupied.add(item);
  }

  int row = 0, column = 0;
  for (auto& item : plan.items) {
    if (!item.rows.definite()) {
      const bool pinned = item.columns.definite();
      if (dense) row = column = 0;
      if (pinned) {
        if (item.columns.start < column) ++row;
        column = item.columns.start;
      }
      // §8.5 step 4: a wrapped search cannot succeed until at least
      // one skipped interval loses its blocker. A sparse search that
      // started mid-row still needs to try the next row's prefix.
      int wrap = column ? row + 1 : max_rows;
      for (;;) {
        if (column + item.columns.span > plan.columns) {
          column = 0;
          row = wrap;
          wrap = max_rows;
        }
        item.columns.start = column;
        item.rows.start = std::min(row, max_rows);
        if (row >= max_rows) break;
        const auto next = occupied.next(item, pinned);
        if (next.row == row) break;
        if (pinned) row = next.row;
        else {
          column = next.column;
          wrap = std::min(wrap, next.row);
        }
      }
      // Preserve the hypothetical cursor sequence for overflow, but
      // a dense restart must also see the cells on the actual last row.
      if (row < max_rows) occupied.add(item);
      else row = max_rows;
      if (row >= row_limit) {
        clamp(item.rows, row_limit);
        occupied.add(item);
      }
    }
    plan.rows = std::max(plan.rows, item.rows.end());
  }
}

} // namespace

Plan place_items(const Spec& spec, std::span<const AnyElement> children) {
  const bool transpose = spec.flow == GridAutoFlow::column ||
                         spec.flow == GridAutoFlow::column_dense;
  Plan plan;
  plan.items.reserve(children.size());
  for (const auto& child : children) {
    if (!child || child->position() != Position::relative) continue;
    auto [columns, rows] = resolve_item(*child, spec);
    if (columns.definite()) plan.before_columns = std::max(plan.before_columns, -columns.start);
    if (rows.definite()) plan.before_rows = std::max(plan.before_rows, -rows.start);
    plan.items.push_back({child.get(), columns, rows});
  }
  std::stable_sort(plan.items.begin(), plan.items.end(), [](const Item& a, const Item& b) {
    return a.element->grid_placement().order < b.element->grid_placement().order;
  });
  plan.columns = spec.columns.count() + plan.before_columns;
  plan.rows = spec.rows.count() + plan.before_rows;
  int max_columns = plan.before_columns + track_limit;
  int max_rows = plan.before_rows + track_limit;
  // A subgrid can span both implicit sides of its parent. Search the
  // full range, but commit each placement within the shared tracks.
  if (spec.columns.inherited) max_columns = axis_limit;
  if (spec.rows.inherited) max_rows = axis_limit;
  if (transpose) {
    std::swap(plan.columns, plan.rows);
    std::swap(max_columns, max_rows);
  }
  // §9: a locked item can overflow a shared axis, but its hypothetical
  // tracks must not widen the wrap boundary for the §8.5 step 4 cursor.
  if (transpose ? spec.rows.inherited : spec.columns.inherited)
    max_columns = plan.columns;
  const int row_limit = (transpose ? spec.columns.inherited : spec.rows.inherited)
      ? plan.rows : max_rows;
  for (auto& item : plan.items) {
    if (item.columns.definite()) item.columns.start += plan.before_columns;
    if (item.rows.definite()) item.rows.start += plan.before_rows;
    if (transpose) std::swap(item.columns, item.rows);
    item.columns.span = std::min(item.columns.span, max_columns);
    item.rows.span = std::min(item.rows.span, max_rows);
    plan.columns = std::max(plan.columns,
        std::max(0, item.columns.start) + item.columns.span);
  }
  auto_flow(plan, spec.flow == GridAutoFlow::column_dense ||
                  spec.flow == GridAutoFlow::row_dense, max_columns, max_rows, row_limit);
  if (transpose) std::swap(plan.columns, plan.rows);
  // Bound the implicit tail as well as individual spans (§5.4). Always
  // retain the explicit template and its implicit prefix for line lookup.
  auto bounded = [](int n, int before, const AxisSpec& axis) {
    return axis.inherited ? axis.count() : std::min(n, before + track_limit);
  };
  plan.columns = bounded(plan.columns, plan.before_columns, spec.columns);
  plan.rows = bounded(plan.rows, plan.before_rows, spec.rows);
  for (auto& item : plan.items) {
    if (transpose) std::swap(item.columns, item.rows);
    clamp(item.columns, plan.columns);
    clamp(item.rows, plan.rows);
  }
  return plan;
}

} // namespace cgpui::grid_detail
