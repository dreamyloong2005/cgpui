#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt::crash_detail {

inline void layout_edit(const cgpui::Element& host, cgpui::LayoutInput input) {
  const auto size = host.layout(input).size;
  if (!std::isfinite(size.width + size.height) || size.width < 0 || size.height < 0)
    throw std::runtime_error("invalid editing host size");
}

inline cgpui::Style edit_border(std::istream& in) {
  float edge;
  std::string ink;
  if (!(in >> edge >> ink) || !(edge >= 0 && edge <= 1024) || (ink != "red" && ink != "green"))
    throw std::runtime_error("invalid editable border");
  return cgpui::Style{}.with_border_width({edge, edge, edge, edge})
      .with_border_color(ink == "red" ? cgpui::rgb(255, 0, 0) : cgpui::rgb(0, 128, 0));
}

inline void select_run(cgpui::TextModel& model) {
  model.set_selection(0, model.text().size());
  if (model.selection().collapsed || model.selected_text() != model.text())
    throw std::runtime_error("selection does not cover the editable paragraph");
}

inline std::string edit_document(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  const auto parent_style = edit_border(in);
  const auto absolute = edit_border(in).with_position(Position::absolute);
  std::string initial, select, operation, value;
  if (!(in >> initial >> select >> operation >> value) || select != "select-all" || operation != "insert")
    throw std::runtime_error("unsupported edit operation");
  TextModel text(css_detail::decode(initial));
  FlexElement row(FlexStyle{});
  row.set_box_style(parent_style);
  auto block = std::make_unique<StyledElement>(absolute);
  block->set_position(Position::absolute);
  auto* target = block.get();
  block->children().push_back(std::make_unique<TextElement>(&text));
  row.append_child(std::move(block));
  layout_edit(row, input);
  if (!target->layout_bounds() || !target->child()->layout_bounds() || target->position() != Position::absolute)
    throw std::runtime_error("missing positioned editable content");
  select_run(text);
  const auto replacement = css_detail::decode(value);
  text.insert_text(replacement);
  if (!text.selection().collapsed || text.text() != replacement || !text.can_undo())
    throw std::runtime_error("replacement failed");
  // Empty replacement removes the selected run but keeps its abspos wrapper.
  if (text.text().empty()) target->children().clear();
  layout_edit(row, input);
  if (row.children().front().get() != target || !target->layout_bounds() || (text.text().empty() && target->child()))
    throw std::runtime_error("lost positioned parent after edit");
  return "absolute selected replaced relayout";
}

} // namespace flex_wpt::crash_detail
