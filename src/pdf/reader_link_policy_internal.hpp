#pragma once

#include <string_view>

namespace cgpui::pdf::detail {

// A narrow syntax check for presenting an unmodified URL for confirmation.
// No DNS lookups or trust decision. A match alone never authorizes opening.
[[nodiscard]] bool allowed_https_link(std::string_view uri);

} // namespace cgpui::pdf::detail
