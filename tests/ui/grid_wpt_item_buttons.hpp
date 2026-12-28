#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

// One unwrapped, centered run. The host supplies intrinsic button content;
// the native ButtonElement adds the UA insets and accepts Grid constraints.
class AlignmentButton final : public cgpui::ButtonElement {
 public:
  explicit AlignmentButton(const Box& b)
      : ButtonElement({}, {.base=style_for(b)}, {}, content(b)), label_(label(b)), ink_(box_color(b, "ink_")) {}

  void paint(cgpui::PaintList& list) const override {
    ButtonElement::paint(list);
    const auto [p, size] = layout_bounds().value();
    const auto content = label_.measure(label_.text).logical_size;
    const auto& pad = style_state().base.padding;
    if (size.width < content.width + pad.left + pad.right || size.height < content.height + pad.top + pad.bottom)
      throw std::runtime_error("button label would wrap");
    float x = p.x + (size.width - content.width) / 2;
    const float y = p.y + (size.height - content.height) / 2;
    const float space = label_.measure(" ").logical_size.width;
    std::istringstream words(label_.text);
    for (std::string word; words >> word;) {
      const auto run = label_.measure(word).logical_size;
      list.fill_text({{x, y}, run}, ink_, word, label_.font, label_.em);
      x += run.width + space;
    }
  }

 private:
  static PaintLabel label(const Box& b) {
    PaintLabel run(b);
    run.font.family = "Arial";
    return run;
  }
  // Text supplies the intrinsic contribution, not a definite CSS size.
  static cgpui::AnyElement content(const Box& b) {
    const auto run = label(b);
    return std::make_unique<cgpui::FixedSizeElement>(run.measure(run.text).logical_size);
  }
  PaintLabel label_;
  cgpui::Color ink_;
};

inline std::string item_buttons(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 7)
    throw std::runtime_error("expected three buttons and three PNGs");
  const float available = r.boxes.front().values.at("available_width");
  Images images;
  GridElement grid(checked(parse_grid_template(r.css, r.context)));
  for (std::size_t i = 1; i < r.boxes.size();) {
    if (i > 3) grid.children().push_back(build_item(r, i, images));
    else {
      const auto& b = r.boxes[i++];
      auto item = std::make_unique<AlignmentButton>(b);
      configure(*item, b, checked(parse_grid_placement(b.css, r.context)));
      grid.children().push_back(std::move(item));
    }
  }
  PaintList list;
  if (!r.css.empty()) {
    (void)grid.layout_grid({.constraints={.max_size={available, 584}}});
    grid.paint(list);
  } else {
    // Independent inline reference: the two identical baseline-aligned
    // buttons determine line one. The other button and outer PNGs are
    // vertical-align:top. The middle PNG is the sole baseline on line two.
    float x = 0, h = 0;
    for (std::size_t i = 0; i < grid.children().size(); ++i) {
      auto& item = *grid.children()[i];
      const auto& b = r.boxes[i+1];
      LayoutInput input;
      if (i < 2) input.constraints.min_size = input.constraints.max_size =
          {b.values.at("control_width"), b.values.at("control_height")};
      const auto size = item.layout(input).size;
      if (!i) h = size.height;
      if (i == 3) x = 0;
      if ((i == 1 && size.height != h) || (i == 2 && size.height > h) || x + size.width > available)
        throw std::runtime_error("unsupported inline button reference line");
      item.offset_layout({x, i < 3 ? 0.F : h});
      item.paint(list);
      x += size.width;
    }
  }
  if (std::count_if(list.commands().begin(), list.commands().end(), [](const auto& cmd) {
        return cmd.kind == PaintCommandKind::image;
      }) != 3) throw std::runtime_error("missing alignment images");
  std::ostringstream out;
  out << std::setprecision(9);
  for (int i = 0; i < 3; ++i) {
    const auto [p, size] = grid.children()[i]->layout_bounds().value();
    out << p.x << ' ' << p.y << ' ' << size.width << ' ' << size.height << ' ';
  }
  return out.str() + "|" + paint_commands(list, images);
}

} // namespace grid_wpt
