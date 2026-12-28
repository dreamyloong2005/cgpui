#include "ui_internal.hpp"

namespace cgpui {
namespace {
struct ClipboardCall {
  bool& busy;
  explicit ClipboardCall(bool& flag) : busy(flag) { busy = true; }
  ~ClipboardCall() { busy = false; }
};

// Clipboard services can pump events. Resolve the live owner again before
// editing; the original element and its model may no longer exist.
struct ClipboardTarget {
  const TextModel* identity;
  std::optional<ElementId> owner;
  std::optional<ViewId> view;
  bool focused;
  std::size_t anchor, head;
  std::optional<TextCaretAffinity> affinity;
  std::uint64_t revision;
  std::string text;

  static ViewInputState focus(WindowRuntime& runtime, WindowRuntimeId id) {
    if (id == runtime.root_window_runtime_id()) return runtime.input_state();
    const auto* record = runtime.window_runtime_record(id);
    return record && record->active ? record->input : ViewInputState{};
  }

  static ClipboardTarget capture(WindowRuntime& runtime, WindowRuntimeId id, const TextModel* model) {
    const auto input = focus(runtime, id);
    return {model, input.keyboard_focus_element_owner, input.keyboard_focus_owner, input.focused,
            model ? model->selection_anchor() : 0, model ? model->selection_head() : 0,
            model ? model->caret_affinity() : std::nullopt,
            model ? model->edit_history_status().revision : 0,
            model ? std::string(model->text()) : std::string{}};
  }

  bool matches(WindowRuntime& runtime, WindowRuntimeId id, const TextModel* model) const {
    if (!model || model != identity || model->has_composition()) return false;
    const auto input = focus(runtime, id);
    return input.keyboard_focus_element_owner == owner && input.keyboard_focus_owner == view &&
           input.focused == focused && anchor == model->selection_anchor() && head == model->selection_head() &&
           affinity == model->caret_affinity() && revision == model->edit_history_status().revision &&
           text == model->text();
  }
};
} // namespace

void WindowRuntime::set_clipboard(Clipboard* clipboard) {
  state_->text.clipboard_ = clipboard;
}

std::optional<std::string> WindowRuntime::read_clipboard_text() {
  if (state_->text.clipboard_busy_) return {};
  ClipboardCall call(state_->text.clipboard_busy_);
  if (state_->text.clipboard_ == nullptr) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "read-text",
        .supported = false,
        .succeeded = false,
    });
    return std::nullopt;
  }

  std::optional<std::string> text = state_->text.clipboard_->read_text();
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::clipboard,
      .backend = "runtime",
      .operation = "read-text",
      .supported = true,
      .succeeded = text.has_value(),
      .value_count = text.has_value() ? text->size() : 0U,
  });
  return text;
}

bool WindowRuntime::write_clipboard_text(std::string_view text) {
  if (state_->text.clipboard_busy_) return false;
  ClipboardCall call(state_->text.clipboard_busy_);
  if (state_->text.clipboard_ == nullptr) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "write-text",
        .supported = false,
        .succeeded = false,
        .value_count = text.size(),
    });
    return false;
  }

  const bool succeeded = state_->text.clipboard_->write_text(text);
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::clipboard,
      .backend = "runtime",
      .operation = "write-text",
      .supported = true,
      .succeeded = succeeded,
      .value_count = text.size(),
  });
  return succeeded;
}

bool WindowRuntime::paste_clipboard_text() {
  return paste_text_for_window(root_window_runtime_id());
}

bool WindowRuntime::paste_text_for_window(WindowRuntimeId id) {
  if (state_->text.clipboard_busy_) return false;
  ClipboardCall call(state_->text.clipboard_busy_);
  id = normalize_window_context_id(id);
  if (state_->text.clipboard_ == nullptr) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "paste-text",
        .supported = false,
        .succeeded = false,
    });
    return false;
  }

  auto* original = text_model_for_window(id);
  const auto before = ClipboardTarget::capture(*this, id, original);
  const auto text = original && !original->has_composition()
      ? state_->text.clipboard_->read_text() : std::nullopt;
  auto* model = text_model_for_window(id);
  if (!text || text->empty() || !before.matches(*this, id, model)) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "paste-text",
        .supported = true,
        .succeeded = false,
        .value_count = text ? text->size() : 0U,
    });
    return false;
  }

  model->insert_text(*text, TextInsertHistoryPolicy::separate_edit);
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::clipboard,
      .backend = "runtime",
      .operation = "paste-text",
      .supported = true,
      .succeeded = true,
      .value_count = text->size(),
  });
  return true;
}

bool WindowRuntime::copy_selection_to_clipboard() {
  return copy_text_for_window(root_window_runtime_id());
}

bool WindowRuntime::copy_text_for_window(WindowRuntimeId id) {
  if (state_->text.clipboard_busy_) return false;
  ClipboardCall call(state_->text.clipboard_busy_);
  if (state_->text.clipboard_ == nullptr) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "copy-selection",
        .supported = false,
        .succeeded = false,
    });
    return false;
  }

  TextModel* model = text_model_for_window(id);
  const std::string selected_text = model ? model->selected_text() : std::string{};
  if (selected_text.empty()) {
    record_platform_diagnostic(PlatformDiagnosticEvent{
        .kind = PlatformDiagnosticKind::clipboard,
        .backend = "runtime",
        .operation = "copy-selection",
        .supported = true,
        .succeeded = false,
    });
    return false;
  }
  const bool succeeded = state_->text.clipboard_->write_text(selected_text);
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::clipboard,
      .backend = "runtime",
      .operation = "copy-selection",
      .supported = true,
      .succeeded = succeeded,
      .value_count = selected_text.size(),
  });
  return succeeded;
}

bool WindowRuntime::cut_selection_to_clipboard() {
  return cut_text_for_window(root_window_runtime_id());
}

bool WindowRuntime::cut_text_for_window(WindowRuntimeId id) {
  if (state_->text.clipboard_busy_) return false;
  id = normalize_window_context_id(id);
  const auto before = ClipboardTarget::capture(*this, id, text_model_for_window(id));
  const bool copied = before.identity && !before.identity->has_composition() && copy_text_for_window(id);
  auto* model = text_model_for_window(id);
  const bool succeeded = copied && before.matches(*this, id, model) && model->delete_forward();
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::clipboard,
      .backend = "runtime",
      .operation = "cut-selection",
      .supported = true,
      .succeeded = succeeded,
      .value_count = succeeded ? 1U : 0U,
  });
  return succeeded;
}

} // namespace cgpui
