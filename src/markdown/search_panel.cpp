#include "search_panel_internal.hpp"

#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown::detail {

SearchPanel::SearchPanel(Editor& editor, const std::optional<ImeComposition>& document_draft)
    : editor_(editor), document_draft_(document_draft) {}

void SearchPanel::show(bool replacement) {
  cancel(); // Focus hand-off precedes installation of the updated tree.
  if (!open) {
    const auto [a, b] = std::minmax({editor_.anchor(), editor_.head()});
    if (a != b) fields_[0].seed(editor_.document().source().substr(a, b - a));
    status_.clear();
    open = true;
  }
  fields_[replacement].select_all();
  request_ = replacement;
}

bool SearchPanel::invoke(Action action) {
  // Accessibility actions may arrive between IME updates and the next layout.
  if (!open || composing() || document_draft_) return false;
  if (action == close) {
    cancel();
    open = false;
    restore = true;
    focused_.reset();
    request_.reset();
    return true;
  }
  const auto query = fields_[0].text(), value = fields_[1].text();
  if (query.empty()) status_ = "Enter a search term";
  else if (action == all) {
    const auto n = editor_.replace_all(query, value);
    status_ = n ? "Replaced " + std::to_string(n) : "No changes";
  } else {
    const bool changed = action == replace && editor_.replace_match(query, value);
    const bool found = action == previous ? editor_.find_previous(query) : editor_.find(query);
    if (found) {
      const auto line = editor_.document().line_at(editor_.head()) + 1;
      status_ = (changed ? "Replaced 1     /     " : "") + std::string("Match on line ") + std::to_string(line);
    } else status_ = changed ? "Replaced 1     /     No more matches" : "No matches";
  }
  return true;
}

void SearchPanel::layout(Rect area, DpiScale scale, const WorkbenchTheme& theme) {
  bounds_ = {area.origin, {area.size.width, height}};
  const float widths[count]{46, 46, 70, 42, 36};
  float x = area.origin.x + area.size.width;
  for (unsigned i = count; i-- > 0;) {
    x -= widths[i];
    buttons_[i] = {{x, area.origin.y}, {widths[i], 31}};
    x -= 6;
  }
  const auto width = (x - area.origin.x - 6) / 2;
  for (unsigned i = 0; i < 2; ++i) {
    boxes_[i] = {{area.origin.x + (width + 6) * i, area.origin.y}, {width, 31}};
    fields_[i].layout(boxes_[i], scale, theme);
  }
}

void SearchPanel::append(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent) {
  const auto group = builder.add(parent, WidgetNode{
      .name = "Find and replace", .value = status_, .bounds = bounds_}, true);
  for (unsigned i = 0; i < 2; ++i)
    builder.add(group, WidgetNode{.role = AccessibilityRole::text_input,
        .name = i ? "Markdown replacement" : "Markdown find", .value = std::string(fields_[i].text()),
        .bounds = boxes_[i], .focusable = true, .hit_testable = true, .cursor = CursorShape::text},
        true, &ids_[i]);
  if (request_) {
    builder.request_focus(&ids_[*request_]);
    request_.reset();
  }
  const char* names[count]{"Previous match", "Next match", "Replace", "Replace all", "Close search"};
  for (unsigned i = 0; i < count; ++i) {
    WidgetNode button{.role = AccessibilityRole::button, .name = names[i], .patterns = {.invokable = true},
        .bounds = buttons_[i], .hit_testable = true, .cursor = CursorShape::pointing_hand};
    button.on_action = [weak = weak_from_this(), i](const AccessibilityActionRequested& event) {
      const auto self = weak.lock();
      if (!self || event.kind != AccessibilityActionKind::invoke || !self->invoke(static_cast<Action>(i)))
        return EventResult::unhandled();
      return EventResult::consumed_event();
    };
    builder.add(group, std::move(button));
  }
}

void SearchPanel::paint(PaintList& list, const WorkbenchTheme& t) const {
  fields_[0].paint(list, t, focused_ == 0, "Find in source");
  fields_[1].paint(list, t, focused_ == 1, "Replace with");
  const char* labels[count]{"Prev", "Next", "Replace", "All", "Esc"};
  for (unsigned i = 0; i < count; ++i) {
    const auto box = buttons_[i];
    list.fill_rounded_rect(box, i == next ? t.accent : t.surface_alt, BorderRadii::all(5));
    const auto size = measure_text(labels[i], t.font, 13, list.scale()).logical_size;
    list.fill_text({{box.origin.x + (box.size.width - size.width) / 2, box.origin.y + 7}, box.size},
                   i == next ? t.accent_text : t.text, labels[i], t.font, 13);
  }
  const auto hint = "Enter   Next / replace      Shift+Enter   Previous      Ctrl+Shift+Enter   Replace all";
  list.fill_text({{bounds_.origin.x + 6, bounds_.origin.y + 35}, {bounds_.size.width - 12, 19}},
                 t.text_muted, status_.empty() ? hint : status_.c_str(), t.font, 12);
}

} // namespace cgpui::markdown::detail
