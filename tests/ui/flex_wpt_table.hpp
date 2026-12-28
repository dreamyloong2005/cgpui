#pragma once

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/flex_table.hpp"
#include "flex_wpt_table_baseline.hpp"
#include "flex_wpt_table_columns.hpp"
#include "flex_wpt_table_fields.hpp"
#include "flex_wpt_table_rows.hpp"
#include "flex_wpt_table_spans.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace flex_wpt {

// Measure row groups separately from the single-cell flow host.
class TableBox final : public RowPart, public cgpui::FlexTableMeasurement,
                       public cgpui::GridIntrinsicMeasurement {
  using Size = cgpui::Size;
  using Element = cgpui::Element;
  using Metrics = cgpui::FlexTableMetrics;

  static int role(const Element& child) {
    auto* part = dynamic_cast<const TableBox*>(&child);
    return part ? part->part_.role : 0;
  }

  static Size edges(const cgpui::Style& s) {
    const auto& p = s.padding;
    const auto& b = s.border_width;
    return {p.left + p.right + b.left + b.right, p.top + p.bottom + b.top + b.bottom};
  }

  static Metrics content(const Element& child, float width, cgpui::DpiScale scale) {
    if (const auto* flex = dynamic_cast<const cgpui::FlexElement*>(&child))
      return cell_flex_metrics(*flex, width, scale);
    const auto* box = dynamic_cast<const cgpui::StyledElement*>(&child);
    if (!box) throw std::runtime_error("unsupported table contents");
    const auto& s = box->style();
    const auto extra = edges(s);
    const auto* part = dynamic_cast<const TableBox*>(box);
    Metrics sizes;
    if (part) sizes = part->flex_table_metrics({std::max(0.f, width - extra.width), 0}, scale);
    else if (const auto* run = dynamic_cast<const cgpui::GridIntrinsicMeasurement*>(box)) {
      cgpui::LayoutInput input;
      input.scale = scale;
      sizes.minimum = sizes.maximum = box->layout(input).size;
      sizes.minimum.width = run->grid_min_content_width(scale);
    }
    else if (!box->children().empty()) throw std::runtime_error("nested cell flow");
    for (auto* size : {&sizes.minimum, &sizes.maximum}) {
      const bool min_cell = part && part->part_.role == 2 && size == &sizes.minimum;
      size->width = std::max(size->width, min_cell ? s.min_size.width : s.preferred_size.width) + extra.width;
      size->height = std::max(size->height, s.preferred_size.height) + extra.height;
    }
    return sizes;
  }

 public:
  TableBox(cgpui::Style s, TableFields fields) : RowPart(std::move(s), fields) {}
  float grid_min_content_width(cgpui::DpiScale scale) const override {
    return flex_table_metrics({std::numeric_limits<float>::infinity(), 0}, scale).minimum.width +
           edges(style()).width + style().margin.left + style().margin.right;
  }
  std::optional<float> grid_baseline(Size size, cgpui::DpiScale scale, bool last, bool x) const override {
    if (part_.series) return TableRows(*this).baseline(last);
    return row_baseline(*this, part_.spacing, size, scale, last, x);
  }

  Metrics flex_table_metrics(Size available, cgpui::DpiScale scale) const override {
    if (part_.spans) return SpanningRows(*this, scale).metrics();
    if (part_.series) return TableRows(*this).metrics();
    Metrics result;
    float line = 0, tallest = 0;
    int cells = 0;
    for (const auto& child : children()) {
      if (child->position() == cgpui::Position::absolute) continue;
      const int kind = role(*child);
      const auto m = content(*child, available.width, scale);
      if (kind == 3 || kind == 4) {
        result.captions.height += m.maximum.height;
        continue;
      }
      ++cells;
      const bool group = part_.role == 1 || part_.role == 5;
      const bool atomic = child->flex_item().float_left || child->flex_item().inline_block;
      if (!group && (!atomic || line + m.maximum.width > available.width)) {
        result.minimum.height += tallest;
        line = tallest = 0;
      }
      line += m.maximum.width;
      tallest = std::max(tallest, m.maximum.height);
      result.minimum.width = group ? result.minimum.width + m.minimum.width
                                   : std::max(result.minimum.width, m.minimum.width);
      if (group || atomic) result.maximum.width += m.maximum.width;
      else result.maximum.width = std::max(result.maximum.width, m.maximum.width);
    }
    const auto gap = cells ? part_.spacing : 0;
    result.minimum.height += tallest + gap * 2;
    result.maximum.height = result.minimum.height;
    result.minimum.width += gap * (cells + 1);
    result.maximum.width += gap * (cells + 1);
    if (part_.fixed) fixed_tracks(*this, result.minimum.width, result.maximum.width);
    return result;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    if (part_.spans) return SpanningRows(*this, input.scale).layout(*this, input);
    if (part_.series) return TableRows(*this).layout(*this, input);
    const auto& s = style();
    const auto extra = edges(s);
    auto natural = flex_table_metrics(input.constraints.max_size, input.scale);
    const auto size = cgpui::constrain_size({natural.maximum.width + extra.width,
        natural.maximum.height + natural.captions.height + extra.height}, input.constraints);
    set_layout_bounds({.size=size});
    const auto gap = part_.spacing;
    float top = s.padding.top + s.border_width.top;
    float bottom = size.height - s.padding.bottom - s.border_width.bottom;
    float x = s.padding.left + s.border_width.left;
    const float width = std::max(0.f, size.width - extra.width);
    const auto place = [&](const Element& child, Size target, float left, float y) {
      auto local = input;
      local.constraints = {target, target};
      (void)child.layout(local);
      child.place_layout({{left, y}, target});
    };
    int cells = 0, column = 0;
    TableColumns columns;
    for (const auto& child : children()) {
      if (child->position() == cgpui::Position::absolute) continue;
      const int kind = role(*child);
      if (kind == 2) columns.add(content(*child, width, input.scale),
          !dynamic_cast<const TableBox&>(*child).style().preferred_size.width);
      if (kind != 3 && kind != 4) { ++cells; continue; }
      const auto h = content(*child, width, input.scale).maximum.height;
      if (kind == 4) bottom -= h;
      place(*child, {size.width, h}, 0, kind == 3 ? top - s.border_width.top : bottom);
      if (kind == 3) top += h;
    }
    float line = 0, tallest = 0;
    for (const auto& child : children()) {
      if (child->position() == cgpui::Position::absolute) {
        const auto area = cell_absolute_box(*child, size);
        place(*child, area.size, area.origin.x, area.origin.y);
        continue;
      }
      const int kind = role(*child);
      if (kind == 3 || kind == 4) continue;
      const bool atomic = child->flex_item().float_left || child->flex_item().inline_block;
      auto target = content(*child, width, input.scale).maximum;
      if (kind || part_.role == 1) {
        const float room = std::max(0.f, width - gap * (cells + 1));
        if (kind == 2) target.width = columns.width(column++, room, part_.fixed);
        else if (kind || !target.width) target.width = room / cells;
        if (kind) target.height = std::max(0.f, bottom - top - gap * 2);
        line += gap;
      } else if (line && (!atomic || line + target.width > width)) {
        top += tallest;
        line = tallest = 0;
      }
      place(*child, target, x + line, top + gap);
      line += target.width;
      tallest = std::max(tallest, target.height);
    }
    return {.size=size};
  }
};

} // namespace flex_wpt
