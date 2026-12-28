#include "cgpui/ui/search_field.hpp"

#include "cgpui/core/utf8.hpp"
#include "cgpui/ui/detail/field_clipboard.hpp"

#include <string>

namespace cgpui {
namespace {

bool single_line(std::string_view value, std::size_t kept) {
  constexpr std::size_t limit = 4096;
  return kept <= limit && value.size() <= limit - kept && utf8::single_line(value);
}

} // namespace

void SearchField::seed(std::string_view value) {
  if (!single_line(value, 0)) return;
  // A new session can have identical text, selection and history.
  if (clipboard_busy_) clipboard_cancelled_ = true;
  model_ = TextModel(std::string(value));
  scroll_ = {};
  select_all();
}

void SearchField::select_all() { model_.set_selection(0, text().size()); }
std::string_view SearchField::text() const { return model_.text(); }
bool SearchField::composing() const { return model_.has_composition(); }
void SearchField::cancel() {
  if (clipboard_busy_) clipboard_cancelled_ = true;
  if (composing()) model_.cancel_composition();
}

bool SearchField::accepts(std::string_view incoming) const {
  const auto range = model_.selection();
  return single_line(incoming, text().size() - (range.end - range.start));
}

bool SearchField::key(const KeyboardKey& event, const WindowRuntimeContext& cx) {
  if (event.action != KeyAction::pressed || event.modifiers.alt) return false;
  const auto code = event.key_code;
  const bool command = event.modifiers.control || event.modifiers.super;
  const bool shift = event.modifiers.shift;
  if (command && code >= 'A' && code <= 'Z') {
    switch (code) {
      case 'A':
        if (!composing()) select_all();
        break;
      case 'C': case 'X': case 'V':
        if (clipboard_busy_) break; // Do not clear the outer operation's cancellation.
        clipboard_cancelled_ = false;
        if (const auto edit = detail::field_clipboard_edit(model_, cx, code, clipboard_busy_);
            edit && !clipboard_cancelled_) {
          if (edit->empty()) (void)model_.delete_forward();
          else if (accepts(*edit)) model_.insert_text(*edit, TextInsertHistoryPolicy::separate_edit);
        }
        break;
      case 'Z': case 'Y':
        if (!composing()) (void)(code == 'Y' || shift ? model_.redo() : model_.undo());
        break;
      default: return false;
    }
    return true;
  }

  if (code != 8 && code != 46 && code != 35 && code != 36 && code != 37 && code != 39)
    return false;
  if (composing()) return true;
  using enum TextEditAction;
  const auto range = model_.selection();
  if (code == 8 || code == 46) {
    if (command && range.collapsed)
      (void)model_.apply_edit_action(code == 8 ? extend_previous_word : extend_next_word);
    (void)model_.apply_edit_action(code == 8 ? backspace : delete_forward);
  } else if (code == 35 || code == 36) {
    const auto at = code == 36 ? 0 : text().size();
    model_.set_selection(shift ? model_.selection_anchor() : at, at);
  } else if (!range.collapsed && !shift && !command) {
    const auto at = code == 37 ? range.start : range.end;
    model_.set_selection(at, at);
  } else {
    const bool left = code == 37;
    const auto action = command ? (left ? extend_previous_word : extend_next_word)
                                : (left ? extend_previous : extend_next);
    (void)model_.apply_edit_action(action);
    if (!shift) model_.clear_selection();
  }
  return true;
}

bool SearchField::input(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (const auto* pressed = std::get_if<KeyboardKey>(&event)) return key(*pressed, cx);
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    if (ime->phase == ImeCompositionPhase::update) {
      // Keep even a rejected draft under IME ownership until commit/cancel.
      model_.set_composition(accepts(ime->text) ? text_composition_from_ime(*ime) : TextComposition{});
    } else if (ime->phase == ImeCompositionPhase::commit && !ime->text.empty() && accepts(ime->text)) {
      model_.set_composition_text(ime->text);
      model_.commit_composition();
    } else cancel();
  } else if (const auto* erase = std::get_if<ImeDeleteSurroundingText>(&event)) {
    (void)model_.delete_surrounding_text(erase->before_length, erase->after_length);
    if (composing() && !accepts(model_.composition_text())) model_.set_composition({});
  } else if (const auto* typed = std::get_if<TextInput>(&event)) {
    const auto mods = typed->modifiers;
    if (!composing() && !mods.super && (!mods.control || mods.alt) &&
        !typed->text.empty() && accepts(typed->text)) model_.insert_text(typed->text);
  } else return false;
  return true;
}

} // namespace cgpui
