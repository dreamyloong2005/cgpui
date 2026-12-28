#include "cgpui/ui/text_composition_layout.hpp"

#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "text_composition_paint.hpp"
#include "text_selection_paint_geometry.hpp"

#include <utility>

namespace cgpui {

TextCompositionLayout::TextCompositionLayout(
    const TextModel& model, FontDescriptor font, float font_size, DpiScale scale,
    float max_width, std::string_view prefix, std::string_view suffix) {
  const auto display = text_composition_display(model);
  const auto& composition = model.composition();
  start_ = display.composition_start;
  caret_begin_ = start_ + composition.caret_begin;
  caret_end_ = display.caret;
  caret_visible_ = composition.caret_visible;
  clauses_ = composition.clauses;

  // Inserting the first strong character can change an enclosing isolate.
  // Even an originally LTR slice needs the new paragraph's levels.
  const auto window = prefix.empty() && suffix.empty() ? std::nullopt
      : TextBidiWindow::resolve_display(prefix, display.text, suffix);
  measurement_ = window ? window->measure(std::move(font), font_size, scale)
                        : measure_text(display.text, std::move(font), font_size, scale);
  layout_ = wrap_text_measurement(measurement_, max_width);
}

float TextCompositionLayout::width() const {
  return measurement_.logical_size.width;
}

Rect TextCompositionLayout::start_rect(Point origin) const {
  return text_caret_rect(origin, measurement_, layout_, start_);
}

Rect TextCompositionLayout::caret_rect(Point origin) const {
  return text_caret_rect(origin, measurement_, layout_, caret_end_);
}

} // namespace cgpui
