#include "ui_internal.hpp"
#include "paint_text_decorations_internal.hpp"
#include "paint_text_layout_internal.hpp"

#include <algorithm>

namespace cgpui {

void PaintList::fill_rich_text(
    Rect bounds,
    Color color,
    std::string_view text,
    std::span<const RichTextRun> rich_text_runs,
    std::span<const RichTextInlineImageRun> inline_images,
    FontDescriptor font,
    float font_size) {
  // The plain measurement cache is keyed by a single font. Mixed runs use
  // the native shape cache per effective font, not a stale plain layout.
  const bool styled = std::ranges::any_of(rich_text_runs, [](const RichTextRun& run) {
    return run.attributes.font_weight || run.attributes.font_style;
  });
  std::vector<std::size_t> order;
  const bool strokes = std::ranges::any_of(rich_text_runs, [](const RichTextRun& run) {
    return run.attributes.decorations != RichTextDecoration::none;
  });
  auto paint = styled
      ? detail::layout_text_paint(bounds, color,
            measure_rich_text(text, rich_text_runs, std::move(font), font_size, scale_), strokes ? &order : nullptr)
      : detail::layout_text_paint(bounds, color, text, std::move(font),
                                  font_size, scale_, text_measurement_cache_, strokes ? &order : nullptr);
  paint.rich_text_runs.assign(rich_text_runs.begin(), rich_text_runs.end());
  paint.rich_text_inline_images.assign(inline_images.begin(), inline_images.end());
  if (strokes) detail::paint_text_decorations(*this, paint, order);
  commands_.push_back(PaintCommand{
      .kind = PaintCommandKind::text,
      .text = std::move(paint),
      .clip_rect = current_clip_rect_for(clip_stack_),
      .clip_stack = clip_stack_record_for(clip_stack_),
      .composition_stack = composition_stack_record_for(metadata_stack_),
      .metadata = metadata_stack_.empty() ? PaintMetadata{}
                                          : metadata_stack_.back()});
}

} // namespace cgpui
