#include "panel.hpp"

#include "cgpui/ui/style_values.hpp"

#include <algorithm>
#include <format>

namespace inspector {
using namespace cgpui;
namespace {
constexpr Color lines = rgb(107, 232, 208);
constexpr Color items = rgb(255, 194, 115);

// Keep an empty line inspectable even if no item survived sampling.
std::size_t slots(const FlexLineSample& line) {
  return std::max<std::size_t>(1, line.items.size());
}
} // namespace

void Panel::select_flex_item(Point logical) {
  const auto* flex = selected_ ? flex_sample(*selected_) : nullptr;
  if (!flex) return;
  // A gap hit reserves the next F6 position without implying an item hit.
  flex_focus_ = FlexFocus::container;
  command_ = 0;
  std::size_t offset = 0;
  for (const auto& line : flex->lines) {
    if (contains(line.bounds, logical)) {
      command_ = offset;
      flex_focus_ = line.items.empty() ? FlexFocus::slot : FlexFocus::line;
    }
    for (std::size_t i = 0; i < line.items.size(); ++i) {
      if (contains(line.items[i].bounds, logical)) {
        flex_focus_ = FlexFocus::slot;
        command_ = offset + i;
        return;
      }
    }
    offset += slots(line);
  }
}

void Panel::paint_flex(PaintList& list) const {
  list.fill_rounded_rect({{16, 460}, {808, 82}}, rgb(28, 37, 54), BorderRadii::all(8));
  const auto caption = [&](float y, std::string_view text, Color color = rgb(205, 220, 239)) {
    list.fill_text({{32, y}, {778, 22}}, color, text, {}, 14);
  };
  const auto* flex = selected_ ? flex_sample(*selected_) : nullptr;
  if (!flex) return caption(472, frame_->flex_samples_incomplete
      ? "Incomplete flex samples" : "Select a flex container to inspect lines.");
  list.fill_text({{558, 386}, {248, 24}}, lines, std::format("Main {}{}   /   gap {:g}",
      flex->horizontal ? "X" : "Y", flex->main_reversed ? " reversed" : "", flex->gap), {}, 14);
  list.fill_text({{558, 416}, {248, 24}}, items, std::format("Cross {}{}   /   line gap {:g}",
      flex->horizontal ? "Y" : "X", flex->cross_reversed ? " reversed" : "", flex->line_gap), {}, 14);
  if (flex->lines.empty()) return caption(472, frame_->flex_samples_incomplete
      ? "Incomplete flex samples" : "This flex container has no lines.");
  std::size_t count = 0;
  for (const auto& line : flex->lines) count += slots(line);
  auto current = command_ % count;
  std::size_t index = 0;
  while (current >= slots(flex->lines[index])) {
    current -= slots(flex->lines[index]);
    ++index;
  }
  const auto& line = flex->lines[index];
  const bool selected_line = flex_focus_ != FlexFocus::container;
  const bool selected_item = flex_focus_ == FlexFocus::slot && !line.items.empty();

  list.push_clip(preview_.image);
  for (const auto& row : flex->lines) {
    if (auto box = preview_.outline(row.bounds))
      list.stroke_rounded_rect(*box, lines, {}, selected_line && &row == &line ? 2 : 1);
    for (const auto& child : row.items)
      if (auto box = preview_.outline(child.bounds)) list.stroke_rounded_rect(*box, items, {}, 1);
  }
  if (selected_item) {
    if (auto box = preview_.outline(line.items[current].bounds)) {
      auto tint = items;
      tint.a = 0.15F;
      list.fill_stroked_rounded_rect(*box, tint, {}, items, 3);
    }
  }
  list.pop_clip();

  if (!selected_line) return caption(470, "No line selected. F6 starts at the first line.");
  caption(470, std::format("Line {}/{}   /   free {:g}   /   auto share {:g}   /   spacing {:g}{}",
      index + 1, flex->lines.size(), line.free_space, line.auto_margin, line.spacing,
      frame_->flex_samples_incomplete ? "   (partial)" : ""), lines);
  if (line.items.empty()) return caption(504, "No sampled items on this line.");
  if (!selected_item) return caption(504, "No item selected. F6 selects the first item on this line.");
  const auto& item = line.items[current];
  caption(504, std::format("F6   Item {}/{}   /   order {}   /   {:g} x {:g}   /   before {:g}{}   /   after {:g}{}",
      current + 1, line.items.size(), item.order, item.bounds.size.width, item.bounds.size.height,
      item.margin_before, item.auto_before ? " auto" : "", item.margin_after, item.auto_after ? " auto" : ""), items);
}
} // namespace inspector
