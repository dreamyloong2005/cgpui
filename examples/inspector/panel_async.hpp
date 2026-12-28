#pragma once

#include <string>
#include <utility>

namespace cgpui { struct AsyncInvalidation; }

namespace inspector {

[[nodiscard]] std::pair<std::string, std::string> async_lines(const cgpui::AsyncInvalidation& request);

} // namespace inspector
