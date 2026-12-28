#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_content_cases {

inline void check_lines(cgpui::FlexElement& root, std::vector<std::string> expected) {
  using namespace cgpui;
  const auto size = root.layout({}).size;
  PaintList paint;
  root.paint(paint);
  std::vector<std::string> rows;
  for (const auto& command : paint.commands()) {
    if (command.kind != PaintCommandKind::text) continue;
    const auto& run = command.text;
    for (const auto& line : run.lines)
      rows.push_back(run.content.substr(line.byte_start, line.byte_end-line.byte_start));
  }
  if (rows != expected)
    throw std::runtime_error("expected " + std::to_string(expected.size()) + " rows for " +
        expected.front() + ", saw " + std::to_string(rows.size()) + ": " + (rows.empty() ? "" : rows.front()));
  const auto& label = dynamic_cast<const LabelElement&>(*root.children().front());
  const auto line = measure_text(label.text(), label.font(), label.font_size()).line_metrics.line_height;
  if (std::abs(size.height-line*expected.size()) > .02f)
    throw std::runtime_error("measured anonymous text height disagrees with painted lines");
}

inline void text_fit() {
  using namespace cgpui;
  const auto style = Style{}.with_font({.family="Noto Sans SC"}).with_font_size(16);
  const std::string sentence = "Flex body in quirks mode should fill viewport except for margins.";
  const auto width = LabelElement(sentence, style).layout({}).size.width;
  FlexElement row(FlexStyle{});
  row.append_text(sentence);
  for (const auto room : {width + 200, width, width - .25f, width}) {
    row.set_box_style(style.with_preferred_size({room, 0}));
    if (room < width) check_lines(row, {sentence.substr(0, sentence.rfind(' ')), "margins."});
    else check_lines(row, {sentence});
  }
  FlexElement late(FlexDirection::row);
  late.append_text("MMMM MMMM MMMM");
  const auto* identity = late.children().front().get();
  const auto pair = LabelElement("MMMM MMMM").layout({}).size.width;
  late.set_box_style(Style{}.with_preferred_size({pair - 4, 0}));
  late.set_css_style({});
  check_lines(late, {"MMMM","MMMM","MMMM"});
  if (late.children().front().get() != identity) throw std::runtime_error("style change replaced text");
  FlexElement moved(FlexStyle{});
  moved.set_box_style(late.box_style());
  FlexElement old(FlexDirection::row);
  old.append_child(late.remove_child(0));
  moved.append_child(old.remove_child(0));
  check_lines(moved, {"MMMM","MMMM","MMMM"});
  FlexElement column(FlexStyle{.direction=FlexFlow::column});
  column.append_text("MMMMMMMM");
  column.set_box_style(Style{}.with_preferred_size({pair/2, 0}));
  check_lines(column, {"MMMMMMMM"});

  const std::string han = "\xe4\xb8\xad\xe6\x96\x87";
  for (const auto flow : {FlexFlow::column, FlexFlow::row}) {
    FlexElement mixed(FlexStyle{.direction=flow});
    mixed.append_text(han + han + " A");
    const auto room = LabelElement(han, style).layout({}).size.width + .5f;
    mixed.set_box_style(style.with_preferred_size({room, 0}));
    check_lines(mixed, {han, han, "A"});
    FlexElement joined(FlexStyle{.direction=flow});
    joined.append_text(han + "AA" + han);
    const auto letters = LabelElement("AA", style).layout({}).size.width;
    joined.set_box_style(style.with_preferred_size({std::max(room, letters), 0}));
    check_lines(joined, {han, "AA", han});
  }
}

} // namespace flex_content_cases
