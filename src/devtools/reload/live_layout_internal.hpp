#pragma once

#include "cgpui/devtools/live_layout.hpp"

#include <map>
#include <string>
#include <vector>

namespace cgpui::devtools::detail {

class JsonCursor;

void parse_live_layout(JsonCursor& in, const std::vector<LayoutField>& rules,
                       std::map<std::string, LayoutOverride>& layout);

} // namespace cgpui::devtools::detail
