#include "workspace_internal.hpp"
#include "preview_hit_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::markdown {

void Workspace::State::choose(Point p, bool extend) {
  if (rows.empty() || !std::isfinite(p.x) || !std::isfinite(p.y)) return;
  const auto relative = (p.y - panes[rich].origin.y - inset) / pitch;
  const auto i = static_cast<std::size_t>(std::clamp(relative, 0.0F, static_cast<float>(rows.size() - 1)));
  const auto& row = rows[i];
  TextVisualCaret hit;
  if (rich && !row.cells.empty()) hit = hit_table(i, p);
  else {
    const auto line = row.measure(rich, theme, scale);
    hit = line_hit(line_rect(i, rich), line, p);
    hit.byte_offset = detail::VisualField{row, rich, 0}.pointer_source(line, hit);
  }
  auto at = hit.byte_offset;
  if (rich && extend && editor.table_range()) {
    // A wide table row uses literal hit testing, but still has real cells.
    // select_table_range rejects another table and its alignment rule.
    if (editor.select_table_range(at)) reveal = true;
    return;
  }
  // Preserve the actual down position when a reverse drag temporarily
  // chooses the other side of an invisible destination at that boundary.
  if (rich && extend && drag_anchor != at) {
    const auto line = editor.document().line_at(drag_anchor);
    const auto press = [&] {
      if (line < top || line - top >= rows.size()) return detail::LabelHit{drag_anchor};
      const auto& start = rows[line - top];
      return detail::label_hit(start.preview, start.raw, start.offset, drag_anchor, drag_anchor < at);
    }();
    const auto move = detail::label_hit(row.preview, row.raw, row.offset, at, at < drag_anchor);
    auto a = drag_anchor, b = at;
    if (detail::label_drag(press, move, a, b)) {
      if (editor.select(a, b)) {
        visual.remember(editor, rich, hit.affinity);
        reveal = true;
      }
      return;
    }
  }
  while (!editor.select(extend ? drag_anchor : at, at) && at > row.offset) --at;
  if (editor.head() == hit.byte_offset) visual.remember(editor, rich, hit.affinity);
  if (!extend) drag_anchor = editor.anchor();
  reveal = true;
}

bool Workspace::State::pointer(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
    if (!std::isfinite(wheel->delta.y) || (!contains(panes[0], wheel->position) &&
                                         !contains(panes[1], wheel->position))) return false;
    const auto amount = wheel->delta.y * (wheel->precise ? 1.0 / pitch : 3.0);
    const auto last = editor.document().line_count() - rows.size();
    top = static_cast<std::size_t>(std::clamp(std::round(top - amount), 0.0, static_cast<double>(last)));
    reveal = false;
    return true;
  }
  if (const auto* move = std::get_if<PointerMoved>(&event); move && selecting) {
    choose(move->position, true);
    return true;
  }
  const auto* button = std::get_if<PointerButton>(&event);
  if (!button || button->button != MouseButton::left) return false;
  if (button->pressed) {
    if (!contains(panes[0], button->position) && !contains(panes[1], button->position)) return false;
    cancel_composition();
    rich = contains(panes[1], button->position);
    cx.request_keyboard_focus(ids[rich]);
    choose(button->position, false);
    if (rich && button->click_count > 1) (void)editor.select_table_range(editor.head());
    selecting = true;
    cx.capture_pointer(ids[rich]);
  } else if (selecting) {
    choose(button->position, true);
    selecting = false;
    cx.release_pointer(ids[rich]);
  } else return false;
  return true;
}

bool Workspace::State::input(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (const auto* pressed = std::get_if<KeyboardKey>(&event)) return key(*pressed, cx);
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    draft.reset();
    if (ime->phase == ImeCompositionPhase::update) {
      exit_table_range();
      discard_commit = false;
      preedit = *ime;
    } else {
      preedit.reset();
      const auto discard = std::exchange(discard_commit, false);
      if (!discard && ime->phase == ImeCompositionPhase::commit && !ime->text.empty()) {
        exit_table_range();
        if (rich) (void)editor.replace_visible(ime->text);
        else (void)editor.replace(ime->text);
      }
    }
    return true;
  }
  if (const auto* erase = std::get_if<ImeDeleteSurroundingText>(&event)) {
    const auto at = editor.head();
    const auto& doc = editor.document();
    const auto i = doc.line_at(at);
    if (i < top || i - top >= rows.size()) return false;
    const auto& row = rows[i - top];
    const auto start = row.offset;
    const auto end = start + row.raw.size();
    if (at < start || at > end) return false;
    const auto a = at - std::min<std::size_t>(at - start, erase->before_length);
    const auto b = at + std::min<std::size_t>(end - at, erase->after_length);
    if (a == b || editor.table_range()) return false;
    const auto anchor = editor.anchor();
    if (!editor.select(a, b)) return false;
    if (!rich) return editor.replace("");
    if (!editor.replace_visible("")) (void)editor.select(anchor, at);
    return true;
  }
  if (const auto* text = std::get_if<TextInput>(&event)) {
    const auto mods = text->modifiers;
    if (preedit || mods.super || (mods.control && !mods.alt) || text->text.empty()) return false;
    if (text->composed && std::exchange(discard_commit, false)) return true;
    exit_table_range();
    return rich ? editor.replace_visible(text->text) : editor.replace(text->text);
  }
  return false;
}

EventResult Workspace::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto* focus = std::get_if<WindowFocused>(&event);
  const auto* capture = std::get_if<PointerCaptureChanged>(&event);
  if (!s.ready || (focus && !focus->focused) || (capture && !capture->captured)) {
    if (!s.ready || focus) s.cancel_composition();
    s.search->release(cx);
    if (std::exchange(s.selecting, false)) cx.release_pointer(s.ids[s.rich]);
    return EventResult::unhandled();
  }
  const auto owner = cx.input_state().keyboard_focus_element_owner;
  // A replacement-range delete can precede the cancelled IME's commit.
  if (s.discard_commit && std::holds_alternative<ImeDeleteSurroundingText>(event) &&
      (owner == s.ids[s.rich] || s.search->field(owner))) return EventResult::consumed_event();
  if (!s.selecting && !s.preedit && s.search->handle(event, cx, owner == s.ids[s.rich], s.discard_commit)) {
    if (s.search->open) s.exit_table_range();
    s.reveal = true;
  } else if (!s.pointer(event, cx)) {
    if (!owner || owner != s.ids[s.rich] || s.selecting || !s.input(event, cx))
      return EventResult::unhandled();
    s.reveal = true;
  }
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::markdown
