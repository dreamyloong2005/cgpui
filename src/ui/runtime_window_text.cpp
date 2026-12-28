#include "ui_internal.hpp"

namespace cgpui {

TextModel* WindowRuntime::text_model_for_window(WindowRuntimeId id) {
  id = normalize_window_context_id(id);
  if (id == root_window_runtime_id()) return focused_text_model();
  const auto* record = find_window_runtime_record(id);
  if (!record || !record->active || !record->input.keyboard_focus_element_owner) return nullptr;
  const auto owner = *record->input.keyboard_focus_element_owner;
  auto it = state_->elements.window_element_hosts_.find(id.value);
  if (it == state_->elements.window_element_hosts_.end()) return nullptr;
  auto& host = it->second;
  if (host.tree) {
    const auto* target = host.tree->get(owner);
    if (!target || !target->enabled()) return nullptr;
  }
  const auto bound = host.text_models.find(owner.value);
  if (bound != host.text_models.end()) return bound->second;
  const auto* input = host.tree ? host.tree->find_as<TextInputElement>(owner) : nullptr;
  return input ? input->model() : nullptr;
}

std::optional<ImeCandidateRect> WindowRuntime::text_ime_rect_for_window(WindowRuntimeId id) {
  id = normalize_window_context_id(id);
  if (id == root_window_runtime_id()) return focused_text_ime_rect();
  auto* model = text_model_for_window(id);
  if (!model) return {};
  const auto& record = *find_window_runtime_record(id);
  const auto owner = *record.input.keyboard_focus_element_owner;
  const auto* tree = element_tree_for_record(record);
  const auto* field = tree ? tree->find_as<TextElement>(owner) : nullptr;
  if (!field || !field->enabled() || field->model() != model) return {};
  const auto rect = field->caret_rect(record.scale);
  if (!rect) return {};
  return ImeCandidateRect{.element_id = owner, .rect = *rect, .byte_offset = model->cursor(),
                          .composition_rect = field->composition_start_rect(record.scale)};
}

void WindowRuntime::apply_record_ime_placement(const WindowRuntimeRecord& record) {
  if (!record.active || !record.window || record.runtime_id == root_window_runtime_id()) return;
  auto it = state_->elements.window_element_hosts_.find(record.runtime_id.value);
  if (it == state_->elements.window_element_hosts_.end()) return;
  auto& host = it->second;
  if (!host.tree || (host.text_drag && record.input.keyboard_focus_element_owner != host.text_drag->element_id))
    host.text_drag.reset();
  publish_ime_placement(record.window, host.ime_placement, text_model_for_window(record.runtime_id),
                        text_ime_rect_for_window(record.runtime_id));
}

// Dynamic trees only. Static views own their own event pipeline. The same
// element number in the root or a different host must not participate.
bool WindowRuntime::dispatch_record_text(WindowRuntimeRecord& record, const PlatformEvent& event) {
  if (!is_keyboard_routed_event(event)) {
    return apply_text_pointer_selection(event, *record.event_route, &record);
  }
  auto* model = text_model_for_window(record.runtime_id);
  if (!model) return false;
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!key) {
    apply_text_input_for_event(event, &record);
    return false;
  }

  const auto& host = state_->elements.window_element_hosts_.at(record.runtime_id.value);
  auto* input = host.tree->find_as<TextInputElement>(*record.input.keyboard_focus_element_owner);
  return handle_text_key(record.runtime_id, input, *model, record.scale, *key, host.text_edits);
}

} // namespace cgpui
