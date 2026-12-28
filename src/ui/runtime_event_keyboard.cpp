#include "ui_internal.hpp"
#include "text_input_visual_internal.hpp"

namespace cgpui {

void WindowRuntime::apply_keyboard_bindings_for_event(
    const PlatformEvent& event, bool& consumed) {
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (key == nullptr) {
    return;
  }

  if (is_focus_traversal_key(*key) &&
      focus_next_element(key->modifiers.shift) &&
      state_->input.current_event_route_.has_value()) {
    state_->input.current_event_route_->target_element_id = state_->input.keyboard_focus_element_owner_;
    refresh_route_ancestry(*state_->input.current_event_route_);
  }

  if (dispatch_key_binding_for_event(*key)) return;

  if (!state_->input.keyboard_focus_element_owner_.has_value()) {
    return;
  }

  TextModel* model = focused_text_model();
  if (model == nullptr) {
    return;
  }

  consumed = handle_text_key(root_window_runtime_id(), routed_text_input(*state_->input.keyboard_focus_element_owner_),
                             *model, state_->windows.scale_, *key, state_->text.text_edit_bindings_);
}

bool WindowRuntime::handle_text_key(WindowRuntimeId id, TextInputElement* input, TextModel& model,
                                    DpiScale scale, const KeyboardKey& key, std::span<const TextEditBinding> edits) {
  std::optional<TextEditAction> edit;
  for (const TextEditBinding& binding : edits) {
    if (binding.key_code == key.key_code && binding.action == key.action &&
        modifiers_equal(binding.modifiers, key.modifiers)) {
      edit = binding.edit_action;
      break;
    }
  }
  const bool same_field = input && input->enabled() && input->model() == &model;
  if (same_field) {
    const auto result = detail::move_text_input(input, scale, key, edit);
    if (result != detail::VisualInputResult::not_applicable) {
      // Explicit bindings have always forwarded the raw key to the view.
      if (result == detail::VisualInputResult::moved) request_paint_for_window(id);
      return !edit;
    }
  }
  if (edit && model.apply_edit_action(*edit) && same_field) request_layout_for_window(id);
  return false;
}

} // namespace cgpui
