#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// CSS Tables 3, §§3.8–3.9: a single row with two non-spanning NBSP
// cells. Each cell's min- and max-content widths coincide. Do not invert
// the first cell's percentage to infer an infinite width for the second.
class PercentTable final : public cgpui::StyledElement {
 public:
  explicit PercentTable(const Request& r)
      : StyledElement(style_for(r.boxes[1])), fraction_(r.boxes[2].values.at("width_percent") / 100) {
    if (fraction_ != 1 || r.boxes[3].values.contains("width_percent"))
      throw std::runtime_error("expected a fully percentage-constrained first cell");
    for (int i = 2; i <= 3; ++i) {
      if (r.boxes[i].get("text_char_0") != 160) throw std::runtime_error("expected NBSP cells");
      children().push_back(measured_label(r, r.boxes[i]));
    }
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    auto& a = *children().front();
    auto& b = *children().back();
    const auto first = a.layout({.scale=input.scale}).size;
    const auto second = b.layout({.scale=input.scale}).size;
    const float minimum = first.width + second.width;
    const float height = std::max({style().preferred_size.height, first.height, second.height});
    // Under intrinsic sizing there is no table width to resolve against.
    // Only distribute percentages after the table receives its used size.
    const auto size = constrain_size({minimum, height}, input.constraints);
    if (!(first.width > 0 && second.width > 0 && size.width >= minimum && size.height >= height))
      throw std::runtime_error("empty or clipped percentage table");
    const float split = std::clamp(fraction_ * size.width, first.width, size.width - second.width);
    a.place_layout({{}, {split, size.height}});
    b.place_layout({{split, 0}, {size.width - split, size.height}});
    set_layout_bounds({.size=size});
    return {.size=size};
  }

 private:
  float fraction_;
};

inline std::string item_table(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 4)
    throw std::runtime_error("expected table and two cells");
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(r.boxes.front())});
  AnyElement table = std::make_unique<PercentTable>(r);
  if (r.boxes[1].get("wrapped")) table = std::make_unique<StyledElement>(Style{}, std::move(table));
  root.children().push_back(std::move(table));
  (void)root.layout_grid({.constraints={.max_size={784, 584}}});
  PaintList list;
  root.paint(list);
  if (list.commands().size() != 4) throw std::runtime_error("missing table or cell backgrounds");
  return paint_commands(list, {});
}

} // namespace grid_wpt
