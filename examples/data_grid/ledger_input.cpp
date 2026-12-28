#include "ledger_scene.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace lab::grid {
using namespace cgpui;

void LedgerScene::begin() {
  if (saving_ || !grid.selection() || !grid.active()) return;
  const auto key = grid.selection()->active;
  if (!grid.editable(key)) {
    status_ = "Read-only column";
    return;
  }
  const auto current = data.loaded(key);
  if (!current || !grid.cell_rect(*grid.active())) {
    status_ = "Select a loaded cell";
    return;
  }
  before_ = *current;
  editor_ = std::make_shared<GridEditor>(key, before_.text);
  status_.clear();
}

void LedgerScene::dismiss(const ViewContext& cx) {
  if (editor_->composing()) retired_preedit_ = true;
  editor_->dismiss(cx);
  editor_.reset();
  cx.request_render();
}

bool LedgerScene::take_cancelled_preedit() {
  return std::exchange(retired_preedit_, false);
}

void LedgerScene::cancel(const ViewContext& cx) {
  if (transfer_ == Transfer::active) transfer_ = Transfer::cancelled;
  // Route focus loss only to this grid. Its own capture owner releases
  // the drag without applying a header drop or resetting the selection.
  (void)grid.handle_event(WindowFocused{false}, cx);
  if (editor_) dismiss(cx);
}

void LedgerScene::filter(std::string value) {
  if (grid.query().filter == value) return;
  auto q = grid.query();
  q.filter = std::move(value);
  ++q.version;
  data.pages.reset();
  grid.set_query(std::move(q));
  status_.clear();
}

bool LedgerScene::shortcut(const KeyboardKey& key, const ViewContext& cx) {
  if (key.action != KeyAction::pressed || key.repeated || key.modifiers.alt ||
      cx.input_state().pointer_captured) return false;
  if (key.modifiers.control || key.modifiers.super) {
    switch (key.key_code) {
      case 'C': transfer(false, cx); break;
      case 'V': if (!saving_) transfer(true, cx); break;
      case 'Z': submit(key.modifiers.shift ? Action::redo : Action::undo, {}, cx); break;
      case 'Y': submit(Action::redo, {}, cx); break;
      default: return false;
    }
  } else if (key.key_code == 113) {
    begin();
  } else if (!embedded_ && key.key_code == 'F') {
    filter(grid.query().filter.empty() ? "even" : "");
  } else if (key.key_code == 'R' && data.pages.failed()) {
    data.pages.reset();
    grid.invalidate_visible();
  } else return false;
  cx.request_render();
  return true;
}

EventResult LedgerScene::handle_event(const PlatformEvent& e, const ViewContext& cx) {
  const auto* key = std::get_if<KeyboardKey>(&e);
  const auto* click = std::get_if<PointerButton>(&e);
  // Some backends send an untagged final result after an editor is gone.
  // Drain that result rather than replacing the next cell's initial selection.
  if (const auto* ime = std::get_if<ImeComposition>(&e); ime && retired_preedit_) {
    if (ime->phase != ImeCompositionPhase::update || editor_) retired_preedit_ = false;
    if (ime->phase != ImeCompositionPhase::update) return EventResult::consumed_event();
  }
  if (editor_) {
    if (key && key->action == KeyAction::pressed && !editor_->composing() &&
        (key->key_code == 13 || key->key_code == 27)) {
      if (key->key_code == 13 && grid.selection() && grid.selection()->active == editor_->key())
        submit(Action::edit, {{editor_->key(), before_, editor_->text()}}, cx);
      dismiss(cx);
      return EventResult::consumed_event();
    }
    // A nested key can dismiss the draft while the clipboard is open.
    const auto current = editor_;
    const bool cancelling_preedit = current->composing() && key && key->key_code == 27;
    if (auto result = current->handle_event(e, cx); result.consumed) {
      if (cancelling_preedit && current == editor_ && !current->composing()) retired_preedit_ = true;
      return result;
    }
    const auto* focus = std::get_if<WindowFocused>(&e);
    if ((focus && !focus->focused) || (click && click->pressed) ||
        std::holds_alternative<PointerScrolled>(e)) dismiss(cx);
  }
  if (key && shortcut(*key, cx)) return EventResult::consumed_event();
  if (click && click->button == MouseButton::left && click->pressed && click->click_count == 2 &&
      !cx.input_state().pointer_captured) {
    if (auto pos = grid.hit_test(click->position); pos && grid.select(*pos)) {
      begin();
      cx.request_render();
      return EventResult::consumed_event();
    }
  }
  return grid.handle_event(e, cx);
}

} // namespace lab::grid
