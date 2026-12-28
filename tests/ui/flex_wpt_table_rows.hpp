#pragma once

#include "flex_wpt_table_fields.hpp"
#include "cgpui/ui/flex_table.hpp"
#include <vector>

namespace flex_wpt {

// Logical-axis layout for non-spanning rows of forced-break square inlines.
// Rows export a single baseline shared by baseline-aligned cells. A row
// without participants exports its lowest content edge (CSS Tables §3.10).
struct RowPart : cgpui::StyledElement {
  TableFields part_;
  RowPart(cgpui::Style s, TableFields p) : StyledElement(std::move(s)), part_(p) {}
};

class TableRows {
  using Size = cgpui::Size;
  struct Row {
    const RowPart* element;
    float start = 0, height = 0, baseline = 0;
    bool caption = false;
  };
  std::vector<Row> rows_;
  std::vector<float> widths_;
  bool vertical_, reverse_;
  float inline_ = 0, block_ = 0, captions_ = 0;
  float first_ = 0, last_ = 0;

  Size physical(float line, float block) const {
    return vertical_ ? Size{block, line} : Size{line, block};
  }
  void measure(Row& row) {
    const auto& children = row.element->children();
    if (children.empty() || (!widths_.empty() && children.size() != widths_.size()))
      throw std::runtime_error("irregular table rows");
    widths_.resize(children.size());
    float after = 0, fallback = 0;
    bool shared = false;
    for (std::size_t i = 0; i < children.size(); ++i) {
      const auto& cell = dynamic_cast<const RowPart&>(*children[i]);
      const auto& p = cell.part_;
      if (p.role != 2 || !cell.children().empty()) throw std::runtime_error("unsupported row cell");
      const auto& s = cell.style();
      const auto& a = s.padding;
      const auto& b = s.border_width;
      const float x = a.left + b.left, y = a.top + b.top;
      const float right = a.right + b.right, bottom = a.bottom + b.bottom;
      const float before = !vertical_ ? y : reverse_ ? right : x;
      const float end = !vertical_ ? bottom : reverse_ ? x : right;
      const float w = (vertical_ ? y + bottom : x + right) + p.em;
      widths_[i] = std::max(widths_[i], w);
      const float height = before + p.em * p.lines + end;
      row.height = std::max(row.height, height);
      if (p.lines) {
        const float base = before + (vertical_ ? p.em / 2 : p.em);
        row.baseline = std::max(row.baseline, base);
        after = std::max(after, height - base);
        shared = true;
      } else fallback = std::max(fallback, -end + height);
    }
    if (shared) row.height = std::max(row.height, row.baseline + after);
    else {
      for (const auto& child : children) {
        const auto& s = dynamic_cast<const RowPart&>(*child).style();
        const float end = !vertical_ ? s.padding.bottom + s.border_width.bottom :
            reverse_ ? s.padding.left + s.border_width.left : s.padding.right + s.border_width.right;
        fallback = std::max(fallback, row.height - end);
      }
      row.baseline = fallback;
    }
  }

 public:
  explicit TableRows(const RowPart& table) {
    const auto mode = table.grid_placement().writing_mode.value_or(cgpui::GridWritingMode::horizontal_tb);
    vertical_ = mode != cgpui::GridWritingMode::horizontal_tb;
    reverse_ = mode == cgpui::GridWritingMode::vertical_rl;
    for (int role : {3, 5, 4}) for (const auto& child : table.children()) {
      const auto& part = dynamic_cast<const RowPart&>(*child);
      if (part.part_.role != role) continue;
      auto& row = rows_.emplace_back(Row{&part, block_});
      if (role == 5) {
        const bool first = widths_.empty();
        measure(row);
        last_ = row.start + row.baseline;
        if (first) first_ = last_;
      } else {
        const auto& s = part.style();
        const auto m = s.margin;
        const float start = !vertical_ ? m.top : reverse_ ? m.right : m.left;
        row.caption = true;
        row.start += start;
        row.height = vertical_ ? s.preferred_size.width : s.preferred_size.height;
        const float extra = vertical_ ? m.left + m.right : m.top + m.bottom;
        captions_ += row.height + extra;
        block_ += extra;
      }
      block_ += row.height;
    }
    if (widths_.empty() || rows_.size() != table.children().size() || table.part_.spacing)
      throw std::runtime_error("unsupported table structure");
    for (float w : widths_) inline_ += w;
  }

  cgpui::FlexTableMetrics metrics() const {
    cgpui::FlexTableMetrics result;
    result.minimum = result.maximum = physical(inline_, block_ - captions_);
    result.captions = physical(0, captions_);
    return result;
  }

  float baseline(bool last) const {
    const float b = last ? last_ : first_;
    return reverse_ ? block_ - b : b;
  }

  cgpui::LayoutOutput layout(const RowPart& table, cgpui::LayoutInput input) const {
    const Size size = cgpui::constrain_size(physical(inline_, block_), input.constraints);
    table.set_layout_bounds({.size=size});
    for (const auto& row : rows_) {
      const auto offset = reverse_ ? size.width - row.start - row.height : row.start;
      const auto origin = physical(0, offset);
      row.element->set_layout_bounds({{origin.width, origin.height}, physical(inline_, row.height)});
      if (row.caption) continue;
      float start = 0;
      for (std::size_t i = 0; i < widths_.size(); ++i) {
        const auto at = physical(start, offset);
        row.element->children()[i]->set_layout_bounds({{at.width, at.height}, physical(widths_[i], row.height)});
        start += widths_[i];
      }
    }
    return {.size=size};
  }
};

} // namespace flex_wpt
