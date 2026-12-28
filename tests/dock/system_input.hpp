#pragma once

#include "../../examples/dock/desktop.hpp"

namespace dock_test {

using Record = lab::dock::Desktop::Record;
enum class Input { activate, down, move, up, escape, close };

// Points are always logical client coordinates in the source window.
// Failed injection is a failed probe, never a reason to dispatch directly.
bool send(const Record& source, Input input, cgpui::Point point = {});
bool active(const Record& window);
bool captured(const Record& window);
const char* input_name();

} // namespace dock_test
