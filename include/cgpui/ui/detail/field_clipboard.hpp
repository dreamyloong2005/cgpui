#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace cgpui {
class TextModel;
struct WindowRuntimeContext;

namespace detail {

// For bounded single-line drafts. Keep the draft and its per-field busy
// flag alive across this call. Other fields may transfer independently.
// No value: copy, failure or stale target. Empty: cut the selection.
// Nonempty: validate the paste against the field's own input policy.
// The host must still check whether the draft was retired by the service.
[[nodiscard]] std::optional<std::string> field_clipboard_edit(
    const TextModel& model, const WindowRuntimeContext& cx, std::uint32_t code, bool& busy);

} // namespace detail
} // namespace cgpui
