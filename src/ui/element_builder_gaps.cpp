#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::column_gap(float gap) && {
  if (flex_) {
    flex_->column_gap = gap;
    flex_->column_gap_percent = 0;
    flex_->column_gap_calculation = {};
  } else {
    auto& grid = ensure_grid();
    grid.column_gap = gap;
    grid.column_gap_percent.reset();
    grid.column_gap_calculation = {};
  }
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_gap(float gap) && {
  if (flex_) {
    flex_->row_gap = gap;
    flex_->row_gap_percent = 0;
    flex_->row_gap_calculation = {};
  } else {
    auto& grid = ensure_grid();
    grid.row_gap = gap;
    grid.row_gap_percent.reset();
    grid.row_gap_calculation = {};
  }
  return std::move(*this);
}

} // namespace cgpui
