#pragma once

#include "cgpui/ui/grid_content.hpp"
#include "flex_text_fit_cases.hpp"

namespace flex_content_cases {

inline void pre_breaks(const std::string& text, int rows, int top_line) {
  using namespace cgpui;
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.append_text(text, GridWhiteSpace::pre);
  const auto line = LabelElement("A").layout({}).size.height;
  if (std::abs(root.layout({}).size.height - rows*line) > .02f)
    throw std::runtime_error("forced breaks should not generate a final phantom line: " + text);
  root.offset_layout({7, 13});
  PaintList paint;
  root.paint(paint);
  if (paint.commands().empty() || std::abs(paint.commands().front().text.bounds.origin.y - 13 - top_line*line) > .02f)
    throw std::runtime_error("pre did not retain the leading empty lines");
}

inline void pre_tabs() {
  using namespace cgpui;
  FlexElement row(FlexStyle{});
  row.append_text("AA\n\tA\n \tA", GridWhiteSpace::pre);
  const auto space = LabelElement(" ").layout({}).size.width;
  const auto letter = LabelElement("A").layout({}).size;
  row.set_box_style(Style{}.with_preferred_size({letter.width, 0}));
  const auto size = row.layout({}).size;
  const auto box = row.children()[0]->layout_bounds().value();
  if (std::abs(box.size.width - 8*space - letter.width) > .02f || std::abs(size.height - 3*letter.height) > .02f)
    throw std::runtime_error("pre auto minimum must include the initial eight-space tab stops");
  PaintList paint;
  row.paint(paint);
  int n = 0;
  for (const auto& command : paint.commands()) {
    const auto& t = command.text;
    if (t.content != "A") continue;
    ++n;
    if (std::abs(t.bounds.origin.x - box.origin.x - 8*space) > .02f ||
        std::abs(t.bounds.origin.y - box.origin.y - n*letter.height) > .02f)
      throw std::runtime_error("pre tab origin was not reset after a forced break");
  }
  if (n != 2) throw std::runtime_error("pre missing glyphs after tab stop");
}

inline void pre_lines() {
  using namespace cgpui;
  const auto narrow = LabelElement("MM").layout({}).size.width;
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.append_text("MM  MM", GridWhiteSpace::pre);
  for (float width : {narrow, narrow*5, narrow}) {
    root.set_box_style(Style{}.with_preferred_size({width, 0}));
    check_lines(root, {"MM  MM"});
    if (std::abs(root.children()[0]->layout_bounds()->size.width - width) > .02f)
      throw std::runtime_error("pre ink overflow expanded the stretched flex item");
  }
  root.append_text("\r", GridWhiteSpace::pre);
  root.append_text("\n  X  \n Y\n", GridWhiteSpace::pre);
  check_lines(root, {"MM  MM","  X  "," Y"});
  pre_breaks("A\n", 1, 0);
  pre_breaks("A\n\n", 2, 0);
  pre_breaks("A\n  ", 2, 0);
  pre_breaks("\n\nA", 3, 2);
  pre_tabs();
}

} // namespace flex_content_cases
