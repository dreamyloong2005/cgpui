#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "flex_wpt_table_rows.hpp"

#include <numeric>

namespace flex_wpt {

// Zero spacing, middle-aligned cells. Each cell hosts one definite-width
// flex container. Reject tracks that need redistribution of span deficits.
class SpanningRows {
  struct Cell {
    const RowPart* node;
    const cgpui::FlexElement* flex;
    std::size_t row, end;
    float left, width;
    cgpui::Size child;
  };
  std::vector<Cell> cells_;
  std::vector<float> edges_;
  cgpui::Size size_{};

 public:
  SpanningRows(const RowPart& table, cgpui::DpiScale scale) {
    const auto& rows = table.children();
    size_.width = table.style().preferred_size.width;
    if (table.part_.role != 1 || table.part_.spacing || rows.empty() || size_.width <= 0)
      throw std::runtime_error("indefinite spanning grid");
    const bool fixed = table.part_.fixed;
    const auto& first = dynamic_cast<const RowPart&>(*rows.front()).children();
    std::vector<float> tracks;
    for (const auto& part : first) {
      const auto specified = dynamic_cast<const RowPart&>(*part).style().preferred_size.width;
      if (fixed ? specified != 0 : specified <= 0) throw std::runtime_error("mixed column widths");
      tracks.push_back(fixed ? size_.width / static_cast<float>(first.size()) : specified);
    }
    if (std::abs(std::accumulate(tracks.begin(), tracks.end(), 0.f) - size_.width) > .001f)
      throw std::runtime_error("unallocated column space");
    std::vector<std::size_t> occupied(tracks.size());
    edges_.push_back(0);
    for (std::size_t r = 0; r < rows.size(); ++r) {
      const auto& row = dynamic_cast<const RowPart&>(*rows[r]);
      if (row.part_.role != 5) throw std::runtime_error("missing spanning row");
      std::size_t col = 0;
      float height = 0, x = 0;
      for (const auto& part : row.children()) {
        while (col < tracks.size() && occupied[col] > r) x += tracks[col++];
        const auto& cell = dynamic_cast<const RowPart&>(*part);
        const auto end = r + cell.part_.rowspan;
        if (col >= tracks.size() || end > rows.size() || cell.part_.role != 2 || cell.children().size() != 1)
          throw std::runtime_error("invalid spanning cell");
        const auto& flex = dynamic_cast<const cgpui::FlexElement&>(*cell.children().front());
        const auto w = flex.box_style().preferred_size.width;
        if (w <= 0 || (!fixed && (w > tracks[col] || cell.style().preferred_size.width != tracks[col])))
          throw std::runtime_error("unsupported intrinsic column");
        cgpui::LayoutInput input{.scale=scale};
        input.constraints.max_size.width = std::max(w, tracks[col]);
        const auto natural = flex.layout(input).size;
        cells_.push_back({&cell, &flex, r, end, x, tracks[col], natural});
        if (end == r + 1) height = std::max(height, natural.height);
        occupied[col] = end;
        x += tracks[col++];
      }
      if (height <= 0 || std::any_of(occupied.begin(), occupied.end(), [r](auto i) { return i <= r; }))
        throw std::runtime_error("missing row height or cell");
      size_.height += height;
      edges_.push_back(size_.height);
    }
  }

  cgpui::FlexTableMetrics metrics() const { return {size_, size_, {}}; }

  cgpui::LayoutOutput layout(const RowPart& table, cgpui::LayoutInput input) const {
    const auto size = cgpui::constrain_size(size_, input.constraints);
    table.set_layout_bounds({.size=size});
    for (std::size_t i = 0; i < table.children().size(); ++i)
      table.children()[i]->set_layout_bounds({{0, edges_[i]}, {size_.width, edges_[i+1]-edges_[i]}});
    for (const auto& cell : cells_) {
      const auto y = edges_[cell.row], h = edges_[cell.end] - y;
      if (h < cell.child.height) throw std::runtime_error("spanning height deficit");
      cell.node->set_layout_bounds({{cell.left, y}, {cell.width, h}});
      cell.flex->place_layout({{cell.left, y + (h - cell.child.height) / 2}, cell.child});
    }
    return {.size=size};
  }
};

} // namespace flex_wpt
