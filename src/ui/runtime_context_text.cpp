#include "ui_internal.hpp"

#include <utility>

namespace cgpui {

void WindowRuntimeContext::bind_text_model(
    ElementId element_id,
    TextModel* model) const {
  const auto id = runtime.normalize_window_context_id(window_runtime_id);
  if (id == runtime.root_window_runtime_id()) return runtime.bind_text_model(element_id, model);
  const auto* record = runtime.find_window_runtime_record(id);
  if (!record || !record->active || !element_id.value) return;
  auto& models = runtime.state_->elements.window_element_hosts_[id.value].text_models;
  if (model) models[element_id.value] = model;
  else models.erase(element_id.value);
}

bool WindowRuntimeContext::mutate_focused_text_model(
    FocusedTextModelMutation mutation) const {
  if (!mutation) {
    return false;
  }

  TextModel* model = runtime.text_model_for_window(window_runtime_id);
  if (model == nullptr) {
    return false;
  }

  mutation(*model);
  return true;
}

std::optional<ImeCandidateRect> WindowRuntimeContext::focused_text_ime_rect()
    const {
  return runtime.text_ime_rect_for_window(window_runtime_id);
}

AccessibilityTreeSnapshot WindowRuntimeContext::accessibility_snapshot()
    const {
  return runtime.accessibility_snapshot_for_window(window_runtime_id);
}

bool WindowRuntimeContext::paste_clipboard_text() const {
  return runtime.paste_text_for_window(window_runtime_id);
}

bool WindowRuntimeContext::copy_selection_to_clipboard() const {
  return runtime.copy_text_for_window(window_runtime_id);
}

bool WindowRuntimeContext::cut_selection_to_clipboard() const {
  return runtime.cut_text_for_window(window_runtime_id);
}

} // namespace cgpui
