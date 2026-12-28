// Declaration fragment included inside WindowRuntime. No runtime state.
[[nodiscard]] TextModel* text_model_for_window(WindowRuntimeId id);
[[nodiscard]] std::optional<ImeCandidateRect> text_ime_rect_for_window(WindowRuntimeId id);
void apply_record_ime_placement(const WindowRuntimeRecord& record);
[[nodiscard]] bool dispatch_record_text(WindowRuntimeRecord& record, const PlatformEvent& event);
[[nodiscard]] bool paste_text_for_window(WindowRuntimeId id);
[[nodiscard]] bool copy_text_for_window(WindowRuntimeId id);
[[nodiscard]] bool cut_text_for_window(WindowRuntimeId id);
