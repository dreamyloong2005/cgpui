#include "editor_internal.hpp"

#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {

bool same_rect(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
      a.size.width == b.size.width && a.size.height == b.size.height;
}

void place_ime(PlatformWindow& window, const TextModel& model, Rect start, Rect caret) {
  // text-input-v3 limits surrounding text to 4,000 bytes. Keep offsets
  // relative to the reported slice, without splitting a UTF-8 sequence.
  const auto text = model.text();
  const auto cursor = model.cursor();
  auto first = cursor > 2'000 ? cursor - 2'000 : 0;
  auto last = std::min(text.size(), first + 4'000);
  if (last == text.size()) first = last > 4'000 ? last - 4'000 : 0;
  while (first < cursor && is_utf8_continuation_byte(text[first])) ++first;
  while (last < text.size() && is_utf8_continuation_byte(text[last])) --last;
  const auto anchor = std::clamp(model.selection_anchor(), first, last) - first;
  const auto surrounding = text.substr(first, last - first);
  const auto previous = window.state().ime_text_input_placement;
  if (previous && previous->byte_offset == cursor - first && previous->selection_anchor == anchor &&
      previous->surrounding_text == surrounding && same_rect(previous->rect, start) &&
      previous->candidate_rect && same_rect(*previous->candidate_rect, caret)) return;
  window.set_ime_text_input_placement(ImeTextInputPlacement{
      .rect = start, .candidate_rect = caret, .byte_offset = cursor - first,
      .surrounding_text = std::string(surrounding), .selection_anchor = anchor});
}

} // namespace

GridEditor::GridEditor(GridKey key, std::string text) : state_(std::make_unique<State>()) {
  state_->key = key;
  state_->model = TextModel(std::move(text));
  state_->model.set_selection(0, state_->model.text().size());
}

GridEditor::~GridEditor() = default;
GridKey GridEditor::key() const { return state_->key; }
std::string GridEditor::text() const { return std::string(state_->model.text()); }
bool GridEditor::composing() const { return state_->model.has_composition(); }

void GridEditor::layout(Rect bounds, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (s.retired) return;
  s.cell = bounds;
  const auto theme = workbench_theme(cx.runtime.system_appearance());
  s.style.font = theme.font;
  s.style.font_size = theme.font_size;
  TextInputElement input(s.model, s.style);
  const auto measured = measure_text(input.display_text(), s.style.font, s.style.font_size, cx.scale);
  const float inset = std::min(8.0F, bounds.size.width / 4);
  const float width = std::max(1.0F, bounds.size.width - 2 * inset);
  const float height = std::max(1.0F, measured.line_metrics.line_height);
  // Avoid wrapping a long value. Shape and hit-test the full line, then
  // translate it just far enough to keep the composition caret in view.
  s.content = {{bounds.origin.x + inset, bounds.origin.y + (bounds.size.height - height) / 2},
               {std::max(width, measured.logical_size.width + 2), height}};
  input.place_layout(s.content);
  auto caret = input.caret_rect(cx.scale).value_or(s.content);
  const float x = caret.origin.x - s.content.origin.x;
  s.scroll = std::clamp(s.scroll, 0.0F, s.content.size.width - width);
  s.scroll = std::max(0.0F, std::max(std::min(s.scroll, x), x + caret.size.width - width));
  s.content.origin.x -= s.scroll;
  caret.origin.x -= s.scroll;
  input.place_layout(s.content);
  auto start = input.composition_start_rect(cx.scale).value_or(caret);
  start.origin.x = std::max(bounds.origin.x, start.origin.x);
  // The grid owns focus; no runtime text-model binding may survive a row
  // being recycled. Forward placement only for the one visible editor.
  place_ime(cx.platform_window, s.model, start, caret);
}

void GridEditor::paint(PaintList& list, const WorkbenchTheme& theme) const {
  auto& s = *state_;
  if (s.retired || s.cell.size.width <= 0 || s.cell.size.height <= 0) return;
  list.push_clip(s.cell);
  list.fill_rect(s.cell, theme.surface);
  TextInputElement input(s.model, s.style.with_foreground_color(theme.text));
  input.place_layout(s.content);
  input.paint(list);
  list.stroke_rounded_rect(s.cell, theme.accent, {}, 2);
  list.pop_clip();
}

void GridEditor::dismiss(const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (s.retired) return;
  s.retired = true;
  s.model.cancel_composition();
  cx.platform_window.set_ime_text_input_placement(std::nullopt);
}

} // namespace cgpui
