#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace cgpui { struct MissedAttempt; }

namespace inspector {

[[nodiscard]] std::pair<std::string, std::string> attempt_lines(const cgpui::MissedAttempt& attempt,
                                                              std::uint64_t last = 0);

} // namespace inspector
