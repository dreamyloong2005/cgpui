#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_content_cases {

inline void stretched_text() {
  using namespace cgpui;
  FlexElement root(FlexStyle{});
  root.append_text("Anonymous");
  root.append_child(std::make_unique<LabelElement>("Tall", Style{}.with_font_size(40)));
  root.append_text("Tail");
  (void)root.layout({});
  PaintList list;
  root.paint(list);
  if (list.commands().size() != 3) throw std::runtime_error("stretched text is missing");
  for (auto index : {0, 2}) {
    const auto box = root.children()[index]->layout_bounds().value();
    const auto& text = list.commands()[index].text;
    if (text.bounds.size.width != box.size.width || text.bounds.size.height != box.size.height ||
        text.lines.size() != 1 || text.lines.front().size.height >= box.size.height)
      throw std::runtime_error("stretched anonymous paint must retain box without stretching its glyphs");
  }
}

inline void word_lines() {
  using namespace cgpui;
  stretched_text();
  for (auto direction : {FlexFlow::row, FlexFlow::row_reverse, FlexFlow::column}) {
    FlexElement root(FlexStyle{.direction=direction});
    root.append_text("  MMMM  ");
    root.append_text("MMMM MMMM ");
    const auto& label = dynamic_cast<const LabelElement&>(*root.children().front());
    for (float em : {16.f, 23.f}) {
      const auto style = Style{}.with_font_size(em);
      const auto word = LabelElement("MMMM", style).layout({}).size;
      const auto two = LabelElement("MMMM MMMM", style).layout({}).size.width;
      const auto three = LabelElement("MMMM MMMM MMMM", style).layout({}).size.width;
      // A per-grapheme wrapper puts part of word two on the first line,
      // and consumes all three words in two lines at this width.
      for (int lines : {3, 2, 1, 3}) {
        const auto width = lines == 3 ? two - .25f*word.width : lines == 2 ? two : three;
        root.set_box_style(style.with_preferred_size({width, 0}));
        const auto size = root.layout({}).size;
        if (std::abs(size.height-lines*word.height) > .02f)
          throw std::runtime_error("anonymous Flex text expected " + std::to_string(lines) +
              " lines, measured " + std::to_string(size.height/word.height));
        root.offset_layout({11, 19});
        PaintList paint;
        root.paint(paint);
        const auto top = label.layout_bounds()->origin.y;
        int n = 0;
        for (const auto& command : paint.commands()) {
          if (command.kind != PaintCommandKind::text) continue;
          const auto& text = command.text;
          for (const auto& line : text.lines) {
            const auto actual = text.content.substr(line.byte_start, line.byte_end-line.byte_start);
            const auto want = lines == 1 ? "MMMM MMMM MMMM" : lines == 2 && !n ? "MMMM MMMM" : "MMMM";
            if (actual != want || std::abs(text.bounds.origin.y+line.origin.y-top-n*word.height) > .02f)
              throw std::runtime_error("anonymous Flex line lost its word or position: " + actual);
            ++n;
          }
        }
        if (n != lines || label.text() != "MMMM MMMM MMMM")
          throw std::runtime_error("anonymous line count or source identity changed");
      }
    }
  }
  FlexElement root(FlexStyle{});
  root.append_text("MMMM-");
  root.append_child(std::make_unique<LabelElement>("x"));
  root.append_text("MMMM");
  (void)root.remove_child(1);
  const auto word = LabelElement("MMMM-").layout({}).size;
  root.set_box_style(Style{}.with_preferred_size({word.width+1, 0}));
  (void)root.layout({});
  PaintList paint;
  root.paint(paint);
  if (paint.commands().size() != 2 || paint.commands()[0].text.content != "MMMM-" ||
      paint.commands()[1].text.content != "MMMM")
    throw std::runtime_error("rejoined text lost its hyphen at a soft wrap");
}

} // namespace flex_content_cases
