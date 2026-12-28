#include "reader_internal.hpp"

#include <algorithm>

namespace cgpui::pdf {

bool detail::TextSelection::keyboard_active() const {
  return keys.has_value() || !pending.empty();
}

void detail::TextSelection::step(ReaderStatus& view, SelectionStep command) {
  using enum SelectionMove;
  const auto [move, extend_range] = command;
  auto& status = view.selection;
  const bool active = status.phase == SelectionPhase::ready ||
                      (keys && status.phase == SelectionPhase::no_text);
  const bool backwards = move == left || move == page_up || move == first;
  if (!active || move == page) {
    // Only Select Page supersedes earlier input. When a pointer hit
    // resolves to blank paper, the first queued arrow starts a new
    // range but the remaining arrows still belong to this gesture.
    if (move == page) clear(status);
    anchor = head = {view.page};
    const auto start = backwards ? BoxRange::last : 0;
    const bool single = move == left || move == right;
    keys = BoxRange{start, single ? start : backwards ? 0 : BoxRange::last};
    if (move == page_up && view.page) --head.page;
    if (move == page_down && view.page + 1 < view.pages) ++head.page;
  } else {
    const auto& cursor = result.head;
    auto target = head.page;
    auto index = cursor.index;
    if (move == first || move == last) index = move == first ? 0 : BoxRange::last;
    else if (move == left && index) --index;
    else if (move == right && index + 1 < cursor.count) ++index;
    else {
      if (backwards ? target == 0 : target + 1 >= view.pages) return;
      target = backwards ? target - 1 : target + 1;
      // A page step removes a whole page on the return journey.
      if (move == page_up || move == page_down) {
        const bool end = target == anchor.page ? backwards : target > anchor.page;
        index = end ? BoxRange::last : 0;
      } else index = backwards ? BoxRange::last : 0;
    }
    if (extend_range && std::max(anchor.page, target) - std::min(anchor.page, target) >= selection_pages)
      return;
    head = {target};
    if (!extend_range) anchor = head;
    keys = BoxRange{extend_range ? result.anchor.index : index, index};
  }
  queue(status);
}

bool Reader::State::select_key(const KeyboardKey& key) {
  using enum detail::SelectionMove;
  const auto& mods = key.modifiers;
  detail::SelectionStep step{page, mods.shift};
  if (mods.control || mods.super) {
    if (mods.control == mods.super || mods.shift || key.key_code != 'A') return false;
    if (key.repeated) return true;
  } else if (key.key_code == 37 || key.key_code == 39) {
    step.move = key.key_code == 37 ? left : right;
  } else if (mods.shift && key.key_code >= 33 && key.key_code <= 36) {
    if (key.repeated) return true;
    switch (key.key_code) {
      case 33: step.move = page_up; break;
      case 34: step.move = page_down; break;
      case 35: step.move = last; break;
      case 36: step.move = first; break;
    }
  } else return false;

  if (view.selection.phase == SelectionPhase::loading && step.move != page) {
    // A pointer drag may have just ended. Its anchor and direction are
    // not known until the worker returns. Limit repeat to one queued move.
    if (selection.pending.size() < (key.repeated ? 1U : 32U)) selection.pending.push_back(step);
    return true;
  }
  // The text layer needs an open document, not an uploaded raster.
  // This also covers the first keystroke after changing pages.
  if (!view.pages) return true;
  clear_link();
  clear_search();
  selection.step(view, step);
  return true;
}

void Reader::State::finish_keys() {
  if (!selection.keyboard_active()) return;
  if (view.selection.phase == SelectionPhase::error) {
    selection.cache.reset();
    selection.pending.clear();
    return;
  }
  while (!selection.pending.empty()) {
    const auto step = selection.pending.front();
    selection.pending.erase(selection.pending.begin());
    selection.step(view, step);
    if (selection.queued) return;
  }
  if (!selection.keys) {
    selection.cache.reset();
    return;
  }
  // Only a successfully resolved request may turn the page. go_to()
  // would drop the selection and trigger a second extraction.
  if (view.page != selection.head.page || view.page_offset) {
    view.page = selection.head.page;
    view.page_offset = 0;
    invalidate();
  }
  selection.reveal = selection.result.head.count != 0;
}

} // namespace cgpui::pdf
