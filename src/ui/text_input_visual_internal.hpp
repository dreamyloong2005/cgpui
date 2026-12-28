#pragma once

#include "cgpui/core/event_keyboard.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <optional>

namespace cgpui::detail {

// At an outer edge the key still belongs to the field: never fall back
// to a second logical edit or advance the enclosing view.
enum class VisualInputResult { not_applicable, unchanged, moved };

[[nodiscard]] VisualInputResult move_text_input(
    TextInputElement* input, DpiScale scale, const KeyboardKey& key,
    std::optional<TextEditAction> binding = {});

} // namespace cgpui::detail
