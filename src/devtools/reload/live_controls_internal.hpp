#pragma once

#include "cgpui/devtools/live_controls.hpp"
#include "cgpui/devtools/live_layout.hpp"

#include <map>
#include <string>

namespace cgpui::devtools::detail {

class JsonCursor;

[[nodiscard]] ControlsOverride parse_live_controls(JsonCursor& in, const ControlsField& rule);
void validate_live_controls(JsonCursor& in, const ControlsField& rule, const ControlsOverride& controls,
                            const std::map<std::string, LayoutOverride>& layout);

} // namespace cgpui::devtools::detail
