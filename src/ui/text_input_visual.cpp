#include "text_input_visual_internal.hpp"
#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <algorithm>

namespace cgpui::detail {
namespace {
using Affinity = TextCaretAffinity;
using Caret = TextVisualCaret;
using Lines = std::span<const TextWrapLine>;

TextEditAction arrow_action(bool right, bool extend) {
  using Action = TextEditAction;
  if (extend) return right ? Action::extend_next : Action::extend_previous;
  return right ? Action::move_next : Action::move_previous;
}

// A programmatic byte offset paints at the first matching line and the
// leading edge of the following column. Only a soft seam needs an override.
Caret current_stop(const TextModel& model, Lines lines) {
  const auto byte = model.cursor();
  if (auto affinity = model.caret_affinity()) return {byte, *affinity};
  const auto line = std::ranges::lower_bound(lines, byte, {}, &TextWrapLine::byte_end);
  const bool upper = line != lines.end() && line->byte_end == byte &&
                     line->break_kind == TextWrapBreakKind::soft;
  return {byte, upper ? Affinity::upstream : Affinity::downstream};
}

Caret collapse(const TextMeasurement& measurement, Lines lines, TextSelectionRange range, bool right) {
  // A selection ending at a soft seam includes the previous line only.
  // A selected hard break, in contrast, also reaches the next line.
  const auto byte = right ? range.end : range.start;
  auto line = std::ranges::lower_bound(lines, byte, {}, &TextWrapLine::byte_end);
  if (!right && line != lines.end() && line->byte_end == byte &&
      line->break_kind == TextWrapBreakKind::soft) ++line;
  if (line != lines.end()) {
    if (auto edge = text_visual_selection_edge(measurement, line->column_start, line->column_end,
                                              range.start, range.end, right)) return *edge;
  }
  // No selected glyph on the outside line (e.g. selecting just a CRLF).
  return {byte, right ? Affinity::downstream : Affinity::upstream};
}
} // namespace

VisualInputResult move_text_input(TextInputElement* input, DpiScale scale, const KeyboardKey& key,
                                  std::optional<TextEditAction> binding) {
  using Result = VisualInputResult;
  const bool right = key.key_code == 39, extend = key.modifiers.shift;
  if ((!right && key.key_code != 37) || key.action != KeyAction::pressed || key.system ||
      key.modifiers.control || key.modifiers.alt || key.modifiers.super ||
      (binding && *binding != arrow_action(right, extend)) ||
      !input || !input->enabled() || !input->model()) return Result::not_applicable;

  auto& model = *input->model();
  const auto bounds = input->text_bounds();
  if (!bounds) return Result::not_applicable;
  if (model.has_composition()) return Result::unchanged;
  const auto measurement = measure_text(model.text(), input->font(), input->font_size(), scale);
  const auto layout = wrap_text_measurement(measurement, bounds->size.width);
  const auto range = model.selection();
  std::optional<Caret> next;
  if (!extend && !range.collapsed) {
    next = collapse(measurement, layout.lines, range, right);
  } else {
    const auto from = current_stop(model, layout.lines);
    next = text_visual_step(measurement, layout.lines, from, right);
    if (!next && !text_visual_location(measurement, layout.lines, from)) {
      // A programmatic offset can be inside a grapheme or CRLF.
      return model.apply_edit_action(arrow_action(right, extend)) ? Result::moved : Result::unchanged;
    }
  }
  if (!next) return Result::unchanged;
  model.set_selection(extend ? model.selection_anchor() : next->byte_offset,
                      next->byte_offset, next->affinity);
  return Result::moved;
}

} // namespace cgpui::detail
