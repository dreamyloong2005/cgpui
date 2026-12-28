#include "grid_internal.hpp"

#include <charconv>

namespace cgpui {
using namespace data_grid_detail;
namespace {

void append_extent(std::string& out, double size) {
  // Axis extents are finite and bounded. Preserve fractional logical pixels.
  char digits[32];
  const auto result = std::to_chars(digits, digits + sizeof(digits), size, std::chars_format::fixed);
  if (result.ec == std::errc{}) out.append(digits, result.ptr);
}

} // namespace

std::string DataGrid::State::summary() const {
  std::string value;
  value.reserve(192);
  // Focus stays on the table. Report the active position even in a range
  // selection, without fetching an offscreen value or copying a cell draft.
  if (active) {
    const auto [row, col] = *active;
    const auto& column = columns[col];
    value += "Row " + std::to_string(row + 1) + ", column " + std::to_string(col + 1);
    if (!ready || !x.find(col) || !y.find(row)) value += ", offscreen";
    if (query.sort_by == column.id) value += query.descending ? ", descending" : ", ascending";
    value += ". Width ";
    append_extent(value, column.width);
    value += ", height ";
    append_extent(value, y.axis.extent(row));
    value += ". ";
  }
  value += std::to_string(y.axis.count()) + " rows, " + std::to_string(columns.size()) + " columns.";
  if (active) {
    if (columns[active->column].sortable) value += " S sort.";
    value += " W width, H height, M move right. Shift reverses W, H, M.";
  }
  return value;
}

void DataGrid::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                               bool request_focus) {
  auto& s = *state_;
  const auto table = builder.add(parent, WidgetNode{
      .name = "Data grid", .value = s.summary(), .bounds = s.bounds,
      .focusable = true, .hit_testable = true}, true, &s.element);
  if (request_focus) builder.request_focus(&s.element);
  if (!s.ready) return;
  const auto direction = s.query.descending ? "descending" : "ascending";
  for (const auto& col : s.x.slots) {
    const auto& info = s.columns[col.index];
    builder.add(table, WidgetNode{.role = AccessibilityRole::label,
        .name = info.label, .value = s.query.sort_by == info.id ? direction : "",
        .bounds = {{col.low, s.bounds.origin.y}, {col.high - col.low, header}}});
  }
  // Stable focus/capture stays on the table, never on a recycled cell.
  std::size_t i = 0;
  for (const auto& row : s.y.slots) {
    const auto name = "Row " + std::to_string(row.index + 1) + ", ";
    for (const auto& col : s.x.slots) {
      builder.add(table, WidgetNode{.role = AccessibilityRole::list_item,
          .name = name + s.columns[col.index].label, .value = s.cells[i++],
          .patterns = {.selected = selected({row.index, col.index})},
          .bounds = {{col.low, row.low}, {col.high - col.low, row.high - row.low}}});
    }
  }
}

} // namespace cgpui
