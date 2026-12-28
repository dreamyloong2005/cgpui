#include "reader_internal.hpp"

#include <algorithm>

namespace cgpui::pdf {

void Reader::set_text_selection(bool enabled) {
  auto& s = *state_;
  if (s.view.selection.enabled == enabled) return;
  clear_selection();
  if (enabled) s.clear_search();
  s.view.selection.enabled = enabled;
}

void Reader::clear_selection() {
  state_->selection.clear(state_->view.selection);
}

std::string_view Reader::selected_text() const {
  return state_->selection.result.text;
}

void detail::TextSelection::clear(SelectionStatus& status) {
  stop.request_stop();
  dragging = queued = reveal = false;
  keys.reset();
  pending.clear();
  result = {};
  cache.reset();
  status = {.enabled = status.enabled};
}

void detail::TextSelection::extend(SelectionStatus& status, PageTarget next, bool start) {
  if (start) {
    clear(status);
    dragging = true;
    anchor = next;
  } else if (head.page == next.page && head.at.x == next.at.x && head.at.y == next.at.y) return;
  head = next;
  queue(status);
}

void detail::TextSelection::queue(SelectionStatus& status) {
  queued = true;
  reveal = false;
  result = {};
  status = {.enabled = true, .phase = SelectionPhase::loading,
            .first_page = std::min(anchor.page, head.page), .last_page = std::max(anchor.page, head.page)};
}

void detail::TextSelection::finish() {
  dragging = false;
  if (!queued) cache.reset();
}

} // namespace cgpui::pdf
