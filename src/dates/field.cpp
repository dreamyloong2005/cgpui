#include "field_internal.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::dates_detail {
namespace {

// Validate clipboard and platform input before it reaches shaping. Reject
// whole edits rather than truncating a UTF-8 character or a date component.
bool printable(std::string_view input) {
  for (std::size_t i = 0; i < input.size();) {
    const unsigned char lead = static_cast<unsigned char>(input[i++]);
    if (lead < 0x20 || lead == 0x7f) return false;
    if (lead < 0x80) continue;
    if (lead < 0xc2 || lead > 0xf4) return false;
    const std::size_t tail = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if (input.size() - i < tail) return false;
    const unsigned char second = static_cast<unsigned char>(input[i]);
    if ((lead == 0xc2 && second < 0xa0) || (lead == 0xe0 && second < 0xa0) ||
        (lead == 0xed && second >= 0xa0) || (lead == 0xf0 && second < 0x90) ||
        (lead == 0xf4 && second >= 0x90)) return false;
    if (lead == 0xe2 && second == 0x80 &&
        (input[i + 1] == '\xa8' || input[i + 1] == '\xa9')) return false;
    for (std::size_t j = 0; j < tail; ++j)
      if (!is_utf8_continuation_byte(input[i++])) return false;
  }
  return true;
}

bool equal(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
      a.size.width == b.size.width && a.size.height == b.size.height;
}

} // namespace

Field::Field(std::string text) {
  if (accepts(text)) model_ = TextModel(std::move(text));
  model_.set_selection(0, model_.text().size());
}

std::string Field::text() const { return std::string(model_.text()); }
bool Field::composing() const { return model_.has_composition(); }

bool Field::accepts(std::string_view incoming) const {
  const auto range = model_.selection();
  const auto kept = model_.text().size() - (range.end - range.start);
  return incoming.size() <= 128 - kept && printable(incoming);
}

void Field::layout(Rect bounds, const WindowRuntimeContext& cx) {
  if (dismissed_) return;
  bounds_ = bounds;
  const auto theme = workbench_theme(cx.runtime.system_appearance());
  style_.font = theme.font;
  style_.font_size = theme.font_size;
  TextInputElement input(model_, style_);
  line_ = measure_text(input.display_text(), input.font(), input.font_size(), cx.scale);
  const auto inset = std::min(10.0F, bounds.size.width / 4);
  const auto width = std::max(1.0F, bounds.size.width - 2 * inset);
  const auto height = std::max(input.font_size(), line_.line_metrics.line_height);
  content_ = {{}, {std::max(width, line_.logical_size.width + 2), height}};
  // Scroll in line-local coordinates, then translate once for hit testing,
  // drawing and the platform's composition and candidate rectangles.
  input.place_layout(content_);
  scroll_.set_viewport_size({width, height});
  scroll_.set_content_size(content_.size);
  (void)input.scroll_caret_into_view(scroll_, cx.scale);
  content_.origin = {bounds.origin.x + inset - scroll_.offset().x,
                     bounds.origin.y + (bounds.size.height - height) / 2};
  input.place_layout(content_);
  const auto candidate = input.caret_rect(cx.scale).value_or(content_);
  auto anchor = input.composition_start_rect(cx.scale).value_or(candidate);
  anchor.origin.x = std::max(bounds.origin.x, anchor.origin.x);

  const auto old = cx.platform_window.state().ime_text_input_placement;
  if (old && old->candidate_rect && equal(*old->candidate_rect, candidate) &&
      equal(old->rect, anchor) && old->surrounding_text == model_.text() &&
      old->selection_anchor == model_.selection_anchor() && old->byte_offset == model_.cursor())
    return;
  cx.platform_window.set_ime_text_input_placement(ImeTextInputPlacement{
      .rect = anchor, .candidate_rect = candidate, .byte_offset = model_.cursor(),
      .surrounding_text = text(), .selection_anchor = model_.selection_anchor()});
}

void Field::paint(PaintList& list, const WorkbenchTheme& theme) const {
  if (dismissed_ || bounds_.size.width <= 0 || bounds_.size.height <= 0) return;
  const auto radius = BorderRadii::all(theme.corner_radius);
  list.fill_rounded_rect(bounds_, theme.surface, radius);
  list.push_clip(bounds_);
  TextInputElement text_input(model_, style_.with_foreground_color(theme.text));
  text_input.place_layout(content_);
  text_input.paint(list);
  list.pop_clip();
  list.stroke_rounded_rect(bounds_, theme.accent, radius, 2);
}

void Field::dismiss(const WindowRuntimeContext& cx) {
  if (dismissed_) return;
  dismissed_ = true;
  model_.cancel_composition();
  cx.platform_window.set_ime_text_input_placement(std::nullopt);
}

} // namespace cgpui::dates_detail
