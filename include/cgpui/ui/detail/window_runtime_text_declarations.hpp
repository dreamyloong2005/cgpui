// Declaration fragment included inside WindowRuntime. No runtime state.
void apply_text_input_for_event(const PlatformEvent& event, WindowRuntimeRecord* record = nullptr);
void apply_focused_text_ime_placement();
[[nodiscard]] bool handle_text_key(WindowRuntimeId id, TextInputElement* input, TextModel& model,
                                   DpiScale scale, const KeyboardKey& key, std::span<const TextEditBinding> edits);
void publish_ime_placement(PlatformWindow* window, std::optional<ImeTextInputPlacement>& applied,
                           const TextModel* model, std::optional<ImeCandidateRect> candidate);
[[nodiscard]] bool apply_text_pointer_selection(
    const PlatformEvent& event,
    const EventRoute& route, WindowRuntimeRecord* record = nullptr);
[[nodiscard]] std::optional<TextHitTestResult> text_offset_for_point(
    const TextElement& element, Point point, DpiScale scale) const;
[[nodiscard]] TextInputElement* routed_text_input(ElementId element_id);
[[nodiscard]] const TextInputElement* routed_text_input(
    ElementId element_id) const;
