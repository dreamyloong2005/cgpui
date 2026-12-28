#include "ui_internal.hpp"
#include "runtime_focus_order_internal.hpp"

namespace cgpui {

bool WindowRuntime::focus_next_element(bool reverse) {
  if (state_->elements.owned_element_tree_ == nullptr) {
    return false;
  }

  const auto id = focus_detail::next(
      ordered_focusable_element_ids(), state_->input.keyboard_focus_element_owner_, reverse);
  if (!id) return false;
  request_keyboard_focus(*id);
  if (Element* element = routed_element(*id);
      element != nullptr) {
    element->focus(ElementFocusContext{.element_id = *id});
  }
  return true;
}

} // namespace cgpui
