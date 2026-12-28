#pragma once

#include "grid_wpt_words.hpp"
#include "grid_wpt_word_clip.hpp"
#include "grid_wpt_glyph_label.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/grid_positioning_host.hpp"
#include "cgpui/ui/paint.hpp"

namespace grid_wpt {

inline cgpui::Color box_color(const Box& b, const std::string& key) {
  return cgpui::rgb(static_cast<int>(b.get(key + "r")), static_cast<int>(b.get(key + "g")),
                    static_cast<int>(b.get(key + "b")));
}

class AhemBox final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement,
                      public cgpui::GridPositioningHost {
 public:
  explicit AhemBox(Box b, cgpui::Style s) : StyledElement(std::move(s)), box_(std::move(b)) {}

  void replace_text(Box run) { box_ = std::move(run); words_ = {}; }

  std::optional<cgpui::Point> grid_static_position(const cgpui::Element&) const override {
    if (!box_.get("inline_anchor") && !box_.get("block_anchor")) return {};
    const auto& s = style();
    if (box_.get("block_anchor"))
      return cgpui::Point{s.margin.left + s.padding.left,
          s.margin.top + s.padding.top + words_.lines * box_.get("line_height")};
    return cgpui::Point{s.margin.left + s.padding.left + words_.used,
        s.margin.top + s.padding.top + (words_.lines - 1) * box_.get("line_height")};
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    if (box_.get("vertical")) return box_.get("line_height") + dx();
    return style().preferred_size.width > 0 ? style().preferred_size.width + dx() :
                                             box_.get("min_content") + dx();
  }

  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    if (!box_.get("vertical")) return {};
    const auto& s = style();
    const auto h = s.preferred_size.height > 0 ? s.preferred_size.height : box_.get("min_content");
    return h + s.padding.top + s.padding.bottom + s.margin.top + s.margin.bottom;
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale scale, bool last, bool width) const override {
    const auto kind = !width || box_.get("sideways") ? cgpui::GridBaselineKind::alphabetic
                                                     : cgpui::GridBaselineKind::central;
    return grid_alignment_baseline(size, scale, last, width, kind);
  }

  std::optional<float> grid_alignment_baseline(cgpui::Size size, cgpui::DpiScale, bool last, bool width,
                                               cgpui::GridBaselineKind kind) const override {
    const auto& p = style().padding;
    const auto& m = style().margin;
    const std::string axis = width ? "baseline_x" : "baseline_y";
    if (box_.values.contains(axis)) {
      const auto b = last ? box_.get("last_" + axis, box_.get(axis)) : box_.get(axis);
      return width ? m.left + p.left + b : m.top + p.top + b;
    }
    if (!box_.get("space_width") || width != (box_.get("vertical") != 0)) return {};
    const float lh = box_.get("line_height");
    const float offset = last ? (words_.lines - 1) * lh : 0;
    const float shift = kind == cgpui::GridBaselineKind::alphabetic
        ? box_.get("alphabetic_shift", 0.3F * box_.get("space_width")) : 0;
    if (width) {
      const float x = offset + lh / 2 + (box_.get("vertical_rl") ? shift : -shift);
      return box_.get("vertical_rl") ? size.width - m.right - p.right - x : m.left + p.left + x;
    }
    return p.top + m.top + offset + lh / 2 + shift;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto& m = style().margin;
    const auto& p = style().padding;
    const float dy = m.top + p.top + m.bottom + p.bottom;
    const bool vertical = box_.get("vertical") != 0;
    const float width = vertical ? input.constraints.max_size.height - dy :
                                   input.constraints.max_size.width - dx();
    words_.wrap(box_, width);
    float w = box_.get("max_content"), h = words_.lines * box_.get("line_height");
    if (vertical) std::swap(w, h);
    auto size = cgpui::constrain_size({w + dx(), h + dy}, input.constraints);
    words_.place(box_, size.width - dx(), size.height - dy);
    set_layout_bounds({.size = size});
    return {.size = size};
  }

  void paint(cgpui::PaintList& list) const override {
    if (box_.get("visibility_hidden")) {
      if (!children().empty() || !is_label(box_)) throw std::runtime_error("expected hidden label");
      return;
    }
    StyledElement::paint(list);
    WordClip clip(list, box_, layout_bounds());
    if (box_.get("paint_label"))
      return draw_label(list, box_, words_, style(), layout_bounds().value().origin);
    if (box_.values.contains("block_r") || box_.values.contains("glyph_r")) {
      const auto& s = style();
      const auto origin = layout_bounds().value().origin;
      const auto ink = box_color(box_, box_.values.contains("block_r") ? "block_" : "glyph_");
      for (auto rect : words_.runs) {
        rect.origin.x += origin.x + s.margin.left + s.padding.left;
        rect.origin.y += origin.y + s.margin.top + s.padding.top;
        list.fill_rect(rect, ink);
      }
    }
  }

 private:
  Box box_;
  mutable WordLayout words_;
  float dx() const {
    const auto& s = style();
    return s.padding.left + s.padding.right + s.margin.left + s.margin.right;
  }
};

} // namespace grid_wpt
