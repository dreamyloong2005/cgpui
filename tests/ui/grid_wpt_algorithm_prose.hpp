#pragma once

#include "grid_wpt_style.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// One native run per break opportunity. A literal hyphen remains visible
// before a break but adds no interword space on a continuous line.
class AlgorithmProse final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  AlgorithmProse(const Request& r, std::size_t& i)
      : StyledElement(style_for(r.boxes.at(i))), box_(r.boxes.at(i++)) {
    const int count = static_cast<int>(box_.get("child_count"));
    if (count < 1 || count > 128) throw std::runtime_error("expected a short paragraph");
    for (int k = 0; k < count; ++k) {
      const auto& token = r.boxes.at(i++);
      const auto& label = labels_.emplace_back(token);
      const auto text = label.measure(label.text);
      const float gap = token.get("word_space") ? label.measure(" ").logical_size.width : 0;
      sizes_.push_back(text.logical_size);
      gaps_.push_back(gap);
      baseline_ = std::max(baseline_, text.line_metrics.baseline);
      height_ = std::max(height_, text.logical_size.height);
      minimum_ = std::max(minimum_, text.logical_size.width);
      maximum_ += text.logical_size.width + gap;
    }
    configure(*this, box_, checked(parse_grid_placement(box_.css, r.context)));
  }

  float grid_min_content_width(cgpui::DpiScale) const override { return minimum_; }
  std::optional<float> grid_baseline(cgpui::Size, cgpui::DpiScale, bool last, bool width) const override {
    if (width) return {};
    return style().margin.top + baseline_ + (last && !offsets_.empty() ? offsets_.back().y : 0);
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto width = input.constraints.max_size.width;
    offsets_.clear();
    float x = 0, y = 0;
    for (std::size_t i = 0; i < labels_.size(); ++i) {
      if (x && x + gaps_[i] + sizes_[i].width > width) { x = 0; y += height_; }
      if (x) x += gaps_[i];
      offsets_.push_back({x, y});
      x += sizes_[i].width;
    }
    const auto size = cgpui::constrain_size({maximum_, y + height_ + style().margin.top}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    StyledElement::paint(list);
    const auto p = layout_bounds().value().origin;
    for (std::size_t i = 0; i < labels_.size(); ++i) {
      const auto& word = labels_[i];
      list.fill_text({{p.x+offsets_[i].x, p.y+style().margin.top+offsets_[i].y}, sizes_[i]},
                     box_color(box_, "ink_"), word.text, word.font, word.em);
    }
  }

 private:
  Box box_;
  std::vector<PaintLabel> labels_;
  std::vector<cgpui::Size> sizes_;
  std::vector<float> gaps_;
  mutable std::vector<cgpui::Point> offsets_;
  float minimum_ = 0, maximum_ = 0, height_ = 0, baseline_ = 0;
};

inline std::string algorithm_prose(const Request& r, const std::string& source) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const auto host = style_for(b);
  const bool nested = b.get("flex_parent") != 0, block = b.get("block_parent") != 0;
  std::size_t i = nested || block ? 3 : 1;
  PaintList list;
  if (nested || block) {
    const auto& middle = r.boxes.at(1);
    const auto& inner = r.boxes.at(2);
    auto grid = std::make_unique<GridElement>(checked(parse_grid_template(inner.tracks, r.context)),
                                              StyleState{.base=style_for(inner)});
    grid->children().push_back(std::make_unique<AlgorithmProse>(r, i));
    if (nested) {
      auto flex = std::make_unique<FlexElement>(FlexDirection::row);
      flex->set_box_style(style_for(middle));
      flex->set_align_items(AlignItems::stretch);
      grid->set_flex_shrink(1);
      flex->append_child(std::move(grid));
      GridElement root(checked(parse_grid_template(source, r.context)), {.base=host});
      root.children().push_back(std::move(flex));
      (void)root.layout_grid({});
      root.paint(list);
    } else {
      // Ordinary max-width block with one block-level Grid in normal flow.
      StyledElement root(style_for(middle), std::move(grid));
      const float w = std::min(b.get("width"), middle.get("max_width"));
      LayoutInput room;
      room.constraints.max_size.width = room.constraints.min_size.width =
          w - middle.get("padding_left") - middle.get("padding_right");
      const auto size = root.child()->layout(room).size;
      root.child()->place_layout({{middle.get("padding_left"), middle.get("padding_top")}, size});
      root.set_layout_bounds({{}, {w, size.height+middle.get("padding_top")+middle.get("padding_bottom")}});
      root.paint(list);
    }
  } else if (b.get("plain_block")) {
    AlgorithmProse line(r, i);
    LayoutInput input;
    input.constraints.max_size.width = input.constraints.min_size.width = b.get("width");
    (void)line.layout(input);
    line.paint(list);
  } else {
    GridElement root(checked(parse_grid_template(source, r.context)), {.base=host});
    while (i < r.boxes.size()) root.children().push_back(std::make_unique<AlgorithmProse>(r, i));
    (void)root.layout_grid({});
    root.paint(list);
  }
  if (i != r.boxes.size()) throw std::runtime_error("unexpected prose siblings");
  return paint_commands(list, {});
}

} // namespace grid_wpt
