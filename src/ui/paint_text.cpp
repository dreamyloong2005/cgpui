#include "ui_internal.hpp"
#include "paint_text_layout_internal.hpp"

namespace cgpui {

void PaintList::fill_text(
    Rect bounds,
    Color color,
    std::string_view text,
    FontDescriptor font,
    float font_size) {
  append_text(detail::layout_text_paint(bounds, color, text, std::move(font),
                                        font_size, scale_, text_measurement_cache_));
}

void PaintList::fill_measured_text(Rect bounds, Color color, TextMeasurement measurement) {
  append_text(detail::layout_text_paint(bounds, color, std::move(measurement)));
}

void PaintList::append_text(TextPaint text) {
  commands_.push_back(PaintCommand{
      .kind = PaintCommandKind::text,
      .text = std::move(text),
      .clip_rect = current_clip_rect_for(clip_stack_),
      .clip_stack = clip_stack_record_for(clip_stack_),
      .composition_stack = composition_stack_record_for(metadata_stack_),
      .metadata = metadata_stack_.empty() ? PaintMetadata{}
                                          : metadata_stack_.back()});
}

void PaintList::fill_text_selection(
    Rect rect,
    Color color,
    TextSelectionRange range,
    float font_size) {
  commands_.push_back(PaintCommand{
      .kind = PaintCommandKind::text_selection,
      .text_selection =
          TextSelectionPaint{
              .rect = rect,
              .color = color,
              .range = range,
              .font_size = font_size,
          },
      .clip_rect = current_clip_rect_for(clip_stack_),
      .clip_stack = clip_stack_record_for(clip_stack_),
      .composition_stack = composition_stack_record_for(metadata_stack_),
      .metadata = metadata_stack_.empty() ? PaintMetadata{}
                                          : metadata_stack_.back()});
}

void PaintList::fill_text_caret(
    Rect rect,
    Color color,
    std::size_t byte_offset,
    float font_size) {
  commands_.push_back(PaintCommand{
      .kind = PaintCommandKind::text_caret,
      .text_caret =
          TextCaretPaint{
              .rect = rect,
              .color = color,
              .byte_offset = byte_offset,
              .font_size = font_size,
          },
      .clip_rect = current_clip_rect_for(clip_stack_),
      .clip_stack = clip_stack_record_for(clip_stack_),
      .composition_stack = composition_stack_record_for(metadata_stack_),
      .metadata = metadata_stack_.empty() ? PaintMetadata{}
                                          : metadata_stack_.back()});
}

} // namespace cgpui
