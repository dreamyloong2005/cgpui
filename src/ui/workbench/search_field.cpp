#include "cgpui/ui/search_field.hpp"

#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <string>

namespace cgpui {
namespace {

bool same_rect(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

} // namespace

void SearchField::layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme) {
  bounds_ = bounds;
  if (bounds.size.width <= 0 || bounds.size.height <= 0) return;
  style_.font = theme.font;
  style_.font_size = theme.font_size;
  TextInputElement field(model_, style_);
  line_ = measure_text(field.display_text(), theme.font, theme.font_size, scale);
  const float inset = std::min(8.0F, bounds.size.width / 4);
  const float width = bounds.size.width - 2 * inset;
  const float height = std::max(theme.font_size, line_.line_metrics.line_height);
  viewport_ = {{bounds.origin.x + inset, bounds.origin.y}, {width, bounds.size.height}};

  // Only scroll the text. The same translated line is used for drawing,
  // hit tests and both IME placements, including a scrolled preedit.
  content_ = {{}, {std::max(width, line_.logical_size.width + 2), height}};
  scroll_.set_viewport_size({width, height});
  scroll_.set_content_size(content_.size);
  field.place_layout(content_);
  (void)field.scroll_caret_into_view(scroll_, scale);
  content_.origin = {viewport_.origin.x - scroll_.offset().x,
                     bounds.origin.y + (bounds.size.height - height) / 2};
  field.place_layout(content_);
  candidate_ = field.caret_rect(scale).value_or(content_);
  anchor_ = field.composition_start_rect(scale).value_or(candidate_);
  anchor_.origin.x = std::clamp(anchor_.origin.x, viewport_.origin.x, viewport_.origin.x + width);
}

void SearchField::install_ime(const WindowRuntimeContext& cx) const {
  if (bounds_.size.width <= 0 || bounds_.size.height <= 0) return;
  const auto& old = cx.platform_window.state().ime_text_input_placement;
  if (old && old->candidate_rect && same_rect(*old->candidate_rect, candidate_) &&
      same_rect(old->rect, anchor_) && old->surrounding_text == text() &&
      old->byte_offset == model_.cursor() && old->selection_anchor == model_.selection_anchor())
    return;
  cx.platform_window.set_ime_text_input_placement(ImeTextInputPlacement{
      .rect = anchor_, .candidate_rect = candidate_, .byte_offset = model_.cursor(),
      .surrounding_text = std::string(text()), .selection_anchor = model_.selection_anchor()});
}

void SearchField::paint(PaintList& list, const WorkbenchTheme& theme, bool focused,
                        std::string_view placeholder) const {
  if (bounds_.size.width <= 0 || bounds_.size.height <= 0) return;
  list.fill_stroked_rounded_rect(bounds_, theme.surface, BorderRadii::all(theme.corner_radius),
                                focused ? theme.accent : theme.border, focused ? 2 : 1);
  list.push_clip(viewport_);
  if (text().empty() && !composing() && !placeholder.empty()) {
    auto hint = content_;
    const auto size = measure_text(placeholder, theme.font, theme.font_size, list.scale()).logical_size;
    hint.size.width = std::max(hint.size.width, size.width + 2);
    list.fill_text(hint, theme.text_muted, placeholder, theme.font, theme.font_size);
  }
  if (focused) {
    TextInputElement field(model_, style_.with_foreground_color(theme.text));
    field.place_layout(content_);
    field.paint(list);
  } else if (!text().empty()) {
    list.fill_text(content_, theme.text, text(), theme.font, theme.font_size);
  }
  list.pop_clip();
}

void SearchField::select(Point p, bool extend) {
  if (composing() || bounds_.size.width <= 0 || bounds_.size.height <= 0) return;
  // A pointer press can cancel preedit before the next layout. Never use
  // display byte offsets from that draft against the committed UTF-8 text.
  if (line_.shape_run.text != text())
    line_ = measure_text(text(), style_.font, style_.font_size, line_.shape_run.scale);
  const auto at = hit_test_text_position(line_, content_, p).byte_offset;
  model_.set_selection(extend ? model_.selection_anchor() : at, at);
}

} // namespace cgpui
