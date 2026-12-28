#pragma once

#include "slot.hpp"

#include <optional>

namespace replacement {
[[nodiscard]] std::uint64_t process_id();
[[nodiscard]] std::optional<Logic> load_fixture();
} // namespace replacement
