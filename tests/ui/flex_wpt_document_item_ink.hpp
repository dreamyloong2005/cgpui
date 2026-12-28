#pragma once

#include "flex_wpt_document_item_columns.hpp"
#include "flex_wpt_document_item_controls.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

inline std::string document_item_panel(std::istream& in) {
  using namespace cgpui;
  std::string mode;
  in >> mode;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.empty() || nodes.size() > 12) throw std::runtime_error("unexpected document tree");
  in.seekg(start);
  std::vector<Box> boxes;
  int count;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, count));
  if (mode == "root" || mode == "editor") {
    // Paint the block's ordinary text on the same intrinsic host. An
    // anonymous flex run already paints via its native LabelElement.
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      if (auto* run = dynamic_cast<grid_wpt::AhemBox*>(nodes[i])) {
        auto text = measured_text(boxes[i].text);
        text.values["paint_label"] = 1;
        run->replace_text(std::move(text));
      }
    }
  } else if (mode == "button") {
    if (nodes.size() < 4) throw std::runtime_error("incomplete button");
    auto& button = dynamic_cast<ButtonElement&>(*nodes[nodes.size()-3]);
    document_fill(in, *button.child(), true);
    document_fill(in, *nodes.back());
  } else if (mode == "columns") {
    document_fill(in, *tree);
    document_fill(in, *nodes.back());
  } else if (mode != "words" && mode != "iframe" && mode != "quirks" && mode != "label")
    throw std::runtime_error("unknown document panel mode");
  PaintList list;
  Point origin;
  if (mode == "quirks") {
    if (!(in >> origin.x >> origin.y)) throw std::runtime_error("missing body origin");
    list.fill_rect({{}, {800, 600}}, color(in).value());
    document_fill(in, *tree);
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra document fields");
  const auto size = tree->layout(input).size;
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << '|';
  if (mode == "quirks") tree->place_layout({origin, size});
  tree->paint(list);
  if (mode == "columns" || mode == "words")
    column_words(list, boxes.back().text, nodes.back()->layout_bounds().value(), mode == "columns");
  if (mode == "iframe") frame_stream(out, list, nodes);
  else if (mode == "editor") input_stream(out, list, dynamic_cast<const Editor&>(*nodes.back()));
  else visual_detail::stream(out, list);
  if (mode == "quirks" || mode == "label") {
    // A single-line label may contain a ligature. Preserve UTF-8 ranges
    // to distinguish its ink from advance-only ASCII spaces.
    const auto& label = list.commands().back();
    if (label.kind != PaintCommandKind::text || label.text.lines.size() != 1)
      throw std::runtime_error("unexpected document line");
    out << '|' << label.text.glyphs.size();
    for (const auto& glyph : label.text.glyphs)
      out << ' ' << glyph.key.byte_offset << ' ' << glyph.key.byte_length;
  }
  return out.str();
}

} // namespace flex_wpt::panel_detail
